// File:    src/shm/ShmSync.h
// Owner:   SHM Dev 1
// Purpose: Declares the POSIX named-semaphore wrapper used as a mutex.
// Why:     Isolates sem_open/sem_timedwait/sem_post/sem_close in one small class.

#ifndef SHMSYNC_H
#define SHMSYNC_H

#include <semaphore.h>
#include <string>

// Thin wrapper around one POSIX named semaphore used as a mutex (value 1 = free).
class ShmSync {
public:
    ShmSync() = default;
    ~ShmSync();
    ShmSync(const ShmSync&) = delete;
    ShmSync& operator=(const ShmSync&) = delete;

    // semName must start with '/'. create=true -> O_CREAT (initial value 1,
    // ignored if the semaphore already exists). create=false -> must exist.
    bool open(const std::string& semName, bool create);

    // Wait up to timeoutMs for the key. Returns false on timeout/error
    // (e.g. a crashed process died while holding it).
    bool lock(std::string& error, int timeoutMs = 3000);
    void unlock();

    // sem_close(); if unlinkName also sem_unlink() (removes it from /dev/shm).
    void close(bool unlinkName);

    std::string lastError() const { return lastError_; }

private:
    sem_t*      sem_ = SEM_FAILED;
    std::string name_;
    std::string lastError_;
};

#endif
