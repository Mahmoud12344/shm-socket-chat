// File:    src/shm/ShmSync.cpp
// Owner:   SHM Dev 1
// Purpose: Implements the POSIX named semaphore wrapper.
// Why:     lock() uses a timeout so a crashed holder cannot freeze everyone forever.

#include "ShmSync.h"

#include <cerrno>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <sys/stat.h>

ShmSync::~ShmSync() { close(false); }

bool ShmSync::open(const std::string& semName, bool create) {
    if (sem_ != SEM_FAILED) close(false);

    if (semName.empty() || semName[0] != '/') {
        lastError_ = "Semaphore name must start with '/' (e.g. /os_chat_sem)";
        return false;
    }

    // With O_CREAT but without O_EXCL: if it already exists we just open it and
    // the initial value (1) is NOT applied again -> never resets a held lock.
    sem_t* s = create ? sem_open(semName.c_str(), O_CREAT, 0666, 1u)
                      : sem_open(semName.c_str(), 0);
    if (s == SEM_FAILED) {
        lastError_ = "sem_open(" + semName + ") failed: " + std::strerror(errno);
        return false;
    }
    sem_  = s;
    name_ = semName;
    return true;
}

bool ShmSync::lock(std::string& error, int timeoutMs) {
    if (sem_ == SEM_FAILED) { error = "Semaphore is not open"; return false; }

    timespec deadline{};
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_sec  += timeoutMs / 1000;
    deadline.tv_nsec += static_cast<long>(timeoutMs % 1000) * 1000000L;
    if (deadline.tv_nsec >= 1000000000L) { deadline.tv_sec++; deadline.tv_nsec -= 1000000000L; }

    for (;;) {
        if (sem_timedwait(sem_, &deadline) == 0) return true;
        if (errno == EINTR) continue;               // interrupted by a signal: retry
        error = (errno == ETIMEDOUT)
            ? "Timed out waiting for the semaphore (a crashed run may have left it locked)"
            : std::string("sem_timedwait failed: ") + std::strerror(errno);
        return false;
    }
}

void ShmSync::unlock() {
    if (sem_ != SEM_FAILED) sem_post(sem_);
}

void ShmSync::close(bool unlinkName) {
    if (sem_ != SEM_FAILED) {
        sem_close(sem_);
        sem_ = SEM_FAILED;
    }
    if (unlinkName && !name_.empty()) sem_unlink(name_.c_str());
    name_.clear();
}
