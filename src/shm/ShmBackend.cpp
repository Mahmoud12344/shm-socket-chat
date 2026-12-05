// File:    src/shm/ShmBackend.cpp
// Owner:   SHM Dev 2
// Purpose: Implements ShmBackend (currently a safe stub).
// Why:     Provides a compiling, crash-free placeholder until shared memory IPC is built.

#include "ShmBackend.h"

// Opens/maps POSIX shared memory (`config.shmKey`), opens `sync_`, and starts a reader thread.
// TODO(SHM Dev 2):
// 1. Call shm_open(), ftruncate(fd, sizeof(ShmRingBuffer)), and mmap() into `ring_`.
// 2. Call sync_.open(config.semName, config.createIfMissing).
// 3. Start a background std::thread that checks `ring_->writeSeq` for new messages.
bool ShmBackend::connectSession(const ConnectionConfig &config)
{
    (void)config;
    lastError_ = "Shared memory backend not implemented yet";
    return false;
}

// Writes `text` into the next ring buffer slot while holding the `sync_` semaphore lock.
// TODO(SHM Dev 2): Lock `sync_`, copy username/text into slots[writeSeq % kShmMaxMessages],
// increment writeSeq, and unlock `sync_`.
void ShmBackend::sendMessage(const std::string &text)
{
    (void)text;
}

// Stops the reader thread and releases mapped shared memory and semaphore handles.
// TODO(SHM Dev 2): Join reader thread, munmap(ring_), close shm fd, and shm_unlink() if owner.
void ShmBackend::disconnectSession()
{
    sync_.close(false);
    ring_ = nullptr;
}

// Returns the human-readable error message from the last failed connectSession().
std::string ShmBackend::lastError() const
{
    return lastError_;
}
