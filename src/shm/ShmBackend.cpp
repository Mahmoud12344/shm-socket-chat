// File:    src/shm/ShmBackend.cpp
// Owner:   SHM Dev 2
// Purpose: Implements ShmBackend (shm_open/ftruncate/mmap + semaphore + reader thread).
// Why:     Real shared-memory chat backend replacing the stub.

#include "ShmBackend.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>

namespace {

std::string nowHHMMSS() {
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
    localtime_r(&t, &tmv);
    char buf[16];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", &tmv);
    return buf;
}

// Copy into a fixed char array and ALWAYS '\0'-terminate.
void copyStr(char* dst, std::size_t cap, const std::string& src) {
    std::size_t n = std::min(src.size(), cap - 1);
    std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

// A killed process stays a "zombie" (state Z) until its parent wait()s for it, and
// kill(pid, 0) still succeeds on a zombie. So we also read the state from /proc.
bool isZombie(pid_t pid) {
    char path[64];
    std::snprintf(path, sizeof(path), "/proc/%d/stat", static_cast<int>(pid));
    FILE* f = std::fopen(path, "r");
    if (!f) return false;
    char buf[512];
    std::size_t n = std::fread(buf, 1, sizeof(buf) - 1, f);
    std::fclose(f);
    buf[n] = '\0';
    // Format: "pid (name) S ..." -- the name may contain spaces/parentheses, so use the LAST ')'.
    const char* p = std::strrchr(buf, ')');
    return p && p[1] == ' ' && (p[2] == 'Z' || p[2] == 'X');
}

// kill(pid, 0) sends no signal; it only checks that the process exists.
//   ESRCH -> no such process (dead).   EPERM -> exists but owned by someone else (alive).
bool processIsDead(pid_t pid) {
    if (pid <= 0) return true;                 // never a valid owner
    if (kill(pid, 0) == -1) return errno == ESRCH;
    return isZombie(pid);                      // exists, but maybe already dead-and-unreaped
}

const char* kStaleHelp =
    "Close every chat process, then run: rm -f /dev/shm/os_chat_* /dev/shm/sem.os_chat_*";

} // namespace

ShmBackend::~ShmBackend() { disconnectSession(); }

void ShmBackend::postLocked(const std::string& sender, const std::string& text, bool isSystem) {
    std::uint64_t seq = ring_->writeSeq + 1;
    ShmMessageSlot& s = ring_->slots[seq % kShmMaxMessages];
    copyStr(s.sender, sizeof(s.sender), sender);
    copyStr(s.text,   sizeof(s.text),   text);
    s.isSystem = isSystem ? 1 : 0;
    s.seq      = seq;
    ring_->writeSeq = seq;          // publish last, after the slot is filled
}

int ShmBackend::reapDeadUsersLocked() {
    int removed = 0;
    for (int i = 0; i < kShmMaxUsers; ++i) {
        if (ring_->userNames[i][0] == '\0') continue;   // free slot
        if (i == mySlot_) continue;                     // I am obviously alive
        if (!processIsDead(static_cast<pid_t>(ring_->userPids[i]))) continue;

        std::string name = ring_->userNames[i];
        ring_->userNames[i][0] = '\0';
        ring_->userPids[i]     = 0;
        ++removed;
        postLocked("System", name + " left (connection lost)", true);
    }

    // Self-healing: the counter is always recomputed from the real slots.
    int count = 0;
    for (int i = 0; i < kShmMaxUsers; ++i)
        if (ring_->userNames[i][0] != '\0') ++count;
    ring_->activeUsers = count;
    return removed;
}

bool ShmBackend::connectSession(const ConnectionConfig& cfg) {
    if (connected_) { lastError_ = "Already connected"; return false; }

    if (cfg.shmKey.empty() || cfg.shmKey[0] != '/') {
        lastError_ = "Shared memory key must start with '/' (e.g. /os_chat_shm)";
        return false;
    }
    if (cfg.semName.empty() || cfg.semName[0] != '/') {
        lastError_ = "Semaphore name must start with '/' (e.g. /os_chat_sem)";
        return false;
    }

    username_ = cfg.username.empty() ? "anonymous" : cfg.username;
    shmKey_   = cfg.shmKey;
    mySlot_   = -1;

    if (!sync_.open(cfg.semName, cfg.createIfMissing)) {
        lastError_ = sync_.lastError();
        if (!cfg.createIfMissing) lastError_ += " (room does not exist; tick 'Create if missing')";
        return false;
    }
    if (!sync_.lock()) {
        lastError_ = sync_.lastError() + ". " + kStaleHelp;
        sync_.close(false);
        return false;
    }

    // Everything below runs under the lock, so creation/joining is atomic.
    auto fail = [&](const std::string& msg) {
        lastError_ = msg;
        if (ring_ && ring_ != MAP_FAILED) munmap(ring_, sizeof(ShmRingBuffer));
        ring_ = nullptr;
        if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
        sync_.unlock();
        sync_.close(false);
        return false;
    };

    int flags = O_RDWR | (cfg.createIfMissing ? O_CREAT : 0);
    fd_ = shm_open(cfg.shmKey.c_str(), flags, 0666);
    if (fd_ < 0)
        return fail("shm_open(" + cfg.shmKey + ") failed: " + std::strerror(errno));

    struct stat st{};
    if (fstat(fd_, &st) != 0)
        return fail(std::string("fstat failed: ") + std::strerror(errno));

    const auto size = static_cast<std::size_t>(st.st_size);
    if (size == 0) {
        // New object: size it BEFORE mmap, otherwise touching the mapping gives SIGBUS.
        if (ftruncate(fd_, sizeof(ShmRingBuffer)) != 0)
            return fail(std::string("ftruncate failed: ") + std::strerror(errno));
    } else if (size != sizeof(ShmRingBuffer)) {
        return fail(std::string("Existing shared memory has a different layout (older build?). ") + kStaleHelp);
    }

    void* p = mmap(nullptr, sizeof(ShmRingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
    if (p == MAP_FAILED)
        return fail(std::string("mmap failed: ") + std::strerror(errno));
    ring_ = static_cast<ShmRingBuffer*>(p);

    if (ring_->magic == 0) ring_->magic = kShmLayoutMagic;               // brand-new region
    else if (ring_->magic != kShmLayoutMagic)
        return fail(std::string("Existing shared memory has a different layout (older build?). ") + kStaleHelp);

    // Clean up users that crashed in a previous run before we look for a free slot.
    reapDeadUsersLocked();

    int freeSlot = -1;
    for (int i = 0; i < kShmMaxUsers; ++i)
        if (ring_->userNames[i][0] == '\0') { freeSlot = i; break; }
    if (freeSlot < 0)
        return fail("Room is full (max " + std::to_string(kShmMaxUsers) + " users)");

    copyStr(ring_->userNames[freeSlot], kShmMaxSender, username_);
    ring_->userPids[freeSlot] = static_cast<std::int32_t>(getpid());
    ring_->activeUsers++;
    mySlot_ = freeSlot;

    lastSeenSeq_ = ring_->writeSeq;                 // no old history; we do see our own join notice
    postLocked("System", username_ + " joined", true);
    sync_.unlock();

    connected_ = true;
    running_   = true;
    reader_    = std::thread(&ShmBackend::readerLoop, this);
    return true;
}

void ShmBackend::sendMessage(const std::string& text) {
    if (!connected_) { lastError_ = "Not connected"; return; }
    if (text.empty()) return;

    if (!sync_.lock()) { lastError_ = sync_.lastError(); return; }
    postLocked(username_, text, false);
    sync_.unlock();
}

void ShmBackend::readerLoop() {
    std::vector<std::string> lastUsers;
    bool firstRound = true;
    unsigned tick = 0;

    while (running_) {
        std::vector<ChatMessage> batch;
        std::vector<std::string> users;

        if (sync_.lock(200)) {
            // Heartbeat: every ~500 ms check that every listed user's process is still alive.
            // Done BEFORE reading the ring so the "left" notices it posts are delivered this round.
            if (tick++ % 10 == 0) reapDeadUsersLocked();

            // Reader fell behind by more than 32 messages: older ones were overwritten.
            if (ring_->writeSeq > lastSeenSeq_ + kShmMaxMessages)
                lastSeenSeq_ = ring_->writeSeq - kShmMaxMessages;

            for (std::uint64_t seq = lastSeenSeq_ + 1; seq <= ring_->writeSeq; ++seq) {
                const ShmMessageSlot& s = ring_->slots[seq % kShmMaxMessages];
                if (s.seq != seq) continue;          // slot already overwritten
                ChatMessage m;
                m.sender    = s.sender;
                m.text      = s.text;
                m.timestamp = nowHHMMSS();
                m.isSystem  = (s.isSystem != 0);
                batch.push_back(std::move(m));
            }
            lastSeenSeq_ = ring_->writeSeq;

            for (int i = 0; i < kShmMaxUsers; ++i)
                if (ring_->userNames[i][0] != '\0') users.emplace_back(ring_->userNames[i]);

            sync_.unlock();
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        // Callbacks run OUTSIDE the lock so a slow UI can never block other processes.
        if (onMessageReceived)
            for (const auto& m : batch) onMessageReceived(m);

        if (firstRound || users != lastUsers) {
            lastUsers = users;
            if (onUsersUpdated)     onUsersUpdated(users);
            if (onTelemetryUpdated) onTelemetryUpdated(
                "Shared memory: " + std::to_string(users.size()) + " user(s) online");
        }
        firstRound = false;

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

void ShmBackend::disconnectSession() {
    if (!connected_.exchange(false)) return;       // safe to call when not connected

    running_ = false;
    if (reader_.joinable()) reader_.join();

    bool last = false;
    if (sync_.lock()) {
        postLocked("System", username_ + " left", true);

        // Free MY slot (by index + PID, so users with the same name never clash).
        if (mySlot_ >= 0 && ring_->userPids[mySlot_] == static_cast<std::int32_t>(getpid())) {
            ring_->userNames[mySlot_][0] = '\0';
            ring_->userPids[mySlot_]     = 0;
        }
        mySlot_ = -1;

        // Also drop any crashed users, so "am I last?" is answered correctly and
        // a room full of dead users does not stay in /dev/shm forever.
        reapDeadUsersLocked();

        // The "am I last?" check and the unlink happen under the same lock.
        last = (ring_->activeUsers == 0);
        if (last) shm_unlink(shmKey_.c_str());
        sync_.unlock();
    }
    // If lock() timed out the semaphore is stuck: we just release our own handles.

    if (ring_) { munmap(ring_, sizeof(ShmRingBuffer)); ring_ = nullptr; }
    if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
    sync_.close(last);                              // last user also sem_unlink()s
}
