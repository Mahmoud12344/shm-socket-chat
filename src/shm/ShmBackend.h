// File:    src/shm/ShmBackend.h
// Owner:   SHM Dev 2
// Purpose: Declares ShmBackend, the IChatBackend implementation for shared memory.
// Why:     GUI and CLI tests use it exactly like SocketBackend.

#pragma once
#include "IChatBackend.h"
#include "ShmLayout.h"
#include "ShmSync.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>

class ShmBackend : public IChatBackend {
public:
    ShmBackend() = default;
    ~ShmBackend() override;

    bool        connectSession(const ConnectionConfig& config) override;
    void        sendMessage(const std::string& text) override;
    void        disconnectSession() override;
    std::string lastError() const override { return lastError_; }

private:
    // All *Locked functions must be called while holding the semaphore.
    void postLocked(const std::string& sender, const std::string& text, bool isSystem);

    // Removes users whose process no longer exists (kill -9, crash, Ctrl+C without cleanup),
    // posts a "left" notice for each, and recomputes activeUsers. Returns how many were removed.
    int  reapDeadUsersLocked();

    void readerLoop();

    ShmSync        sync_;
    ShmRingBuffer* ring_ = nullptr;
    int            fd_   = -1;
    int            mySlot_ = -1;            // index of my entry in userNames/userPids
    std::string    shmKey_;
    std::string    username_;
    std::string    lastError_;

    std::uint64_t     lastSeenSeq_ = 0;     // only touched by reader thread after start
    std::atomic<bool> connected_{false};
    std::atomic<bool> running_{false};
    std::thread       reader_;
};
