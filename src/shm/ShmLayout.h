// File:    src/shm/ShmLayout.h
// Owner:   SHM Team (SHM Dev 1 & Dev 2)
// Purpose: Defines the fixed-size memory layout stored inside POSIX shared memory.
// Why:     Both chat processes mmap() the exact same struct layout. We use fixed
//          char[] arrays instead of std::string because std::string holds heap
//          pointers that are invalid in another process's virtual address space.

#pragma once
#include <cstdint>

// Maximum number of messages kept in the circular ring buffer.
constexpr int kShmMaxMessages = 32;

// Maximum byte length (including null terminator) of a sender username.
constexpr int kShmMaxSender = 32;

// Maximum byte length (including null terminator) of one chat message body.
constexpr int kShmMaxText = 256;

// Single fixed-size message slot stored inside ShmRingBuffer.
struct ShmMessageSlot {
    std::uint64_t seq = 0;           // Monotonic ID (1, 2, 3...) so readers spot new posts
    char sender[kShmMaxSender] = {}; // Null-terminated sender name
    char text[kShmMaxText] = {};     // Null-terminated message text
    bool isSystem = false;           // True for join/leave notices, false for user chat
};

// Top-level shared memory region mapped by every participating local process.
struct ShmRingBuffer {
    std::uint64_t writeSeq = 0;                // Total messages written; slot = writeSeq % kShmMaxMessages
    int activeUsers = 0;                       // Count of currently attached processes/users
    ShmMessageSlot slots[kShmMaxMessages] = {}; // Circular array of recent messages
};
