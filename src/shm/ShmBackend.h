// File:    src/shm/ShmBackend.h
// Owner:   SHM Dev 2
// Purpose: Declares ShmBackend, the IChatBackend implementation for shared memory.
// Why:     GUI and CLI tests use it exactly like SocketBackend.

#pragma once
#include "IChatBackend.h"
#include "ShmLayout.h"
#include "ShmSync.h"

#include <array>
#include <mutex>
#include <chrono>
#include <atomic>
#include <cstdint>
#include <string>
#include <thread>

class ShmBackend : public IChatBackend {
public:
    ShmBackend() = default;
    ~ShmBackend() override;

    bool inspectRoom(const ConnectionConfig& config, RoomInfo& info, std::string& error) override;
    bool        connectSession(const ConnectionConfig& config) override;
    void        sendMessage(const std::string& text) override;
    void        disconnectSession() override;
    std::string lastError() const override { return lastError_; }

    bool trySendMessage(const std::string& text, std::string& error) override;
    bool isConnected() const override { return connected_; }

private:
    std::mutex statsMutex_;
    Telemetry stats_;
    bool publish(const std::string& text, std::string& error);
    std::array<std::uint64_t, kShmMaxMessages> ownSeq_{};
    // All *Locked functions must be called while holding the semaphore.
    std::uint64_t postLocked(const std::string& sender, const std::string& text, bool isSystem);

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
