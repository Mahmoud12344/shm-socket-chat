// File:    src/shm/ShmBackend.h
// Owner:   SHM Dev 2
// Purpose: Declares ShmBackend, the IChatBackend implementation for shared memory.
// Why:     Exposes POSIX shared memory + semaphore chat behind IChatBackend so the
//          GUI and CLI tests can use it identically to SocketBackend.

#pragma once
#include "IChatBackend.h"
#include "ShmLayout.h"
#include "ShmSync.h"
#include <string>

// Implements IChatBackend using POSIX shared memory (`shm_open` + `mmap`) and ShmSync.
class ShmBackend : public IChatBackend {
public:
    // Maps the shared memory region, opens the semaphore, and starts the reader thread.
    bool connectSession(const ConnectionConfig& config) override;

    // Writes a new message slot into the shared ring buffer under the semaphore lock.
    void sendMessage(const std::string& text) override;

    // Stops the reader thread, unmaps shared memory, and closes the semaphore.
    void disconnectSession() override;

    // Returns why connectSession() failed, if it returned false.
    std::string lastError() const override;

private:
    ShmSync sync_;
    ShmRingBuffer* ring_ = nullptr;
    std::string lastError_;
};
