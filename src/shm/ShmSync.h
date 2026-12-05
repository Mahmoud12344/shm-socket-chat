// File:    src/shm/ShmSync.h
// Owner:   SHM Dev 1
// Purpose: Declares a simple POSIX named semaphore wrapper for mutual exclusion.
// Why:     Keeps semaphore OS calls (sem_open/sem_wait/sem_post/sem_close) isolated
//          in one small class so Dev 1 and Dev 2 can work without merge conflicts.

#pragma once
#include <string>

// Wraps a POSIX named semaphore (`sem_t*`) used to guard shared memory reads/writes.
class ShmSync {
public:
    // Opens (and creates if `create` is true) the named semaphore `semName`.
    // Returns true on success, or false with a reason in lastError().
    bool open(const std::string& semName, bool create);

    // Acquires the semaphore (blocks until available) before reading/writing SHM.
    void lock();

    // Releases the semaphore after reading/writing SHM is finished.
    void unlock();

    // Closes the semaphore handle and unlinks `semName` from /dev/shm if `unlinkName` is true.
    void close(bool unlinkName);

    // Returns the last error message set when open() fails.
    std::string lastError() const;

private:
    std::string lastError_;
};
