// File:    src/shm/ShmSync.cpp
// Owner:   SHM Dev 1
// Purpose: Implements the POSIX named semaphore wrapper (currently a safe stub).
// Why:     Lets the SHM project compile and run safely while semaphore logic is added.

#include "ShmSync.h"

// Opens or creates the POSIX named semaphore `semName` with initial value 1.
// TODO(SHM Dev 1): Call sem_open(semName.c_str(), O_CREAT, 0666, 1) when `create` is true
// (or sem_open(semName.c_str(), 0) otherwise); store handle or set lastError_ on SEM_FAILED.
bool ShmSync::open(const std::string& semName, bool create) {
    (void)semName;
    (void)create;
    lastError_ = "ShmSync not implemented yet";
    return false;
}

// Decrements (locks) the semaphore so only one process touches shared memory at a time.
// TODO(SHM Dev 1): Call sem_wait() on the opened sem_t* handle.
void ShmSync::lock() {
}

// Increments (unlocks) the semaphore so other processes can access shared memory.
// TODO(SHM Dev 1): Call sem_post() on the opened sem_t* handle.
void ShmSync::unlock() {
}

// Releases this process's semaphore handle and optionally removes the global name.
// TODO(SHM Dev 1): Call sem_close(), and sem_unlink() when `unlinkName` is true.
void ShmSync::close(bool unlinkName) {
    (void)unlinkName;
}

// Returns the human-readable error message from the most recent failed open().
std::string ShmSync::lastError() const {
    return lastError_;
}
