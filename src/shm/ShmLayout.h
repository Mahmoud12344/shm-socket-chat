// File:    src/shm/ShmLayout.h
// Owner:   SHM Team (SHM Dev 1 & Dev 2)
// Purpose: Fixed-size memory layout stored inside POSIX shared memory.
// Why:     Both processes mmap() the same struct; char[] instead of std::string (no heap pointers).

#ifndef SHMLAYOUT_H
#define SHMLAYOUT_H

// Plain structs placed directly inside shared RAM (mmap).
// RULE: only fixed-size POD types here. No std::string / std::vector / pointers,
// because each process maps the memory at a different address.

#include <cstdint>

constexpr int kShmMaxMessages = 32;   // ring buffer slots
constexpr int kShmMaxSender   = 32;   // sender / username bytes (incl. '\0')
constexpr int kShmMaxText     = 256;  // message bytes (incl. '\0')
constexpr int kShmMaxUsers    = 16;   // max users in one room

// Stamped into a new region. If a process finds a different non-zero value, the
// region was made by an older/newer build of this layout and must not be used.
constexpr std::uint32_t kShmLayoutMagic = 0x4F534332;  // "OSC2" (layout v2: adds userPids)

struct ShmMessageSlot {
    std::uint64_t seq;                 // sequence number of the message stored here
    char          sender[kShmMaxSender];
    char          text[kShmMaxText];
    std::int32_t  isSystem;            // 1 = join/leave notice, 0 = normal chat
};

struct ShmRingBuffer {
    std::uint32_t  magic;                                   // layout version check (0 = brand new, zero-filled)
    std::int32_t   activeUsers;                             // number of used user slots
    std::uint64_t  writeSeq;                                // last message number written (0 = none yet)
    char           userNames[kShmMaxUsers][kShmMaxSender];  // "" = free slot
    std::int32_t   userPids[kShmMaxUsers];                  // PID owning each slot, used to detect crashed users
    ShmMessageSlot messages[kShmMaxMessages];                  // message n lives in messages[n % 32]
};

// NOTE: a freshly ftruncate()'d object is all zeros, which is a valid empty
// ShmRingBuffer, so no explicit initialisation step is needed.

#endif
