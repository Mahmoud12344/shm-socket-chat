// File:    include/IChatBackend.h
// Owner:   Whole Team
// Purpose: Defines the shared data structs and abstract IChatBackend interface.
// Why:     Decouples the Qt6 GUI from Sockets and Shared Memory so all 3 sub-teams
//          can code independently and swap backends without changing UI code.

#pragma once
#include <chrono>
#include <cstdint>
#include <optional>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

// Holds all settings collected from the UI (or CLI test) to start a chat session.
// Each backend reads only the fields relevant to its transport mode.
struct ConnectionConfig {
    std::string username;

    // Socket mode fields
    bool isHost = false;
    std::string ip = "127.0.0.1";
    int port = 8080;
    std::string bindAddress = "0.0.0.0";

    // Shared memory mode fields
    std::string shmKey = "/os_chat_shm";
    std::string semName = "/os_chat_sem";
    std::size_t bufferSize = 4096;
    bool createIfMissing = true;
    // Create-new requests fail atomically when the memory object already exists.
    bool createExclusively = false;
};

// Represents one chat line or system notification displayed in the chat window.
struct ChatMessage {
    std::string sender;
    std::string text;
    std::string timestamp;
    bool isSystem = false;
    bool ownWrite = false;
    std::chrono::system_clock::time_point observedAt = std::chrono::system_clock::now();
};

// Structured session metrics. An absent latency means it has not been measured.
struct Telemetry {
    std::uint64_t messagesSent = 0;
    std::uint64_t messagesReceived = 0;
    int onlineUsers = 0;
    std::optional<double> latencyMs;
    std::string detail;
};

// Read-only room snapshot, taken before a participant joins.
struct RoomInfo {
    std::vector<std::string> participants;
    int maxUsers = 0;
    int maxMessages = 0;
    int maxMessageBytes = 0;
    std::size_t memoryBytes = 0;
};

// Common contract implemented by SocketBackend, ShmBackend, and MockBackend.
// The GUI talks strictly to this interface instead of concrete backend classes.
class IChatBackend {
public:
    // Virtual destructor so deleting a derived backend through IChatBackend* is safe.
    virtual ~IChatBackend() = default;

    // UI -> Backend

    // Starts or joins a chat session using `config`.
    // Returns true on success; on failure returns false and explains why in lastError().
    virtual bool connectSession(const ConnectionConfig& config) = 0;

    // Inspect an existing room without registering a user or starting readers.
    // Backends can implement this when their protocol supports room discovery.
    virtual bool inspectRoom(const ConnectionConfig&, RoomInfo&, std::string& error) {
        error = "This backend does not support room inspection.";
        return false;
    }

    // Sends a plain text chat message to the active session.
    virtual void sendMessage(const std::string& text) = 0;

    // Checked publication for callers that need to preserve a failed draft.
    virtual bool trySendMessage(const std::string& text, std::string& error) = 0;
    virtual bool isConnected() const = 0;

    // Gracefully leaves the session, closes OS handles, and joins worker threads.
    virtual void disconnectSession() = 0;

    // Returns a human-readable error message describing why connectSession() failed.
    virtual std::string lastError() const = 0;   // human-readable reason if connectSession failed

    // Backend -> UI (called from worker threads)
    // Backends invoke these from background threads; GUI must forward them to the UI thread (Qt::QueuedConnection).
    // Install callbacks BEFORE connectSession(). Keep them fixed until
    // disconnectSession() returns and all worker threads have joined.
    // Callbacks may run synchronously or on workers; never reenter the backend.
    // Lifecycle and send operations are serialized by the calling thread.

    // Unexpected transport loss. Queue cleanup on the owning thread; this
    // callback can run on a reader that disconnectSession() needs to join.
    std::function<void(const std::string&)> onConnectionLost;

    // Called whenever a chat or system message arrives for display.
    std::function<void(const ChatMessage&)> onMessageReceived;

    // Called whenever the list of currently online usernames changes.
    std::function<void(const std::vector<std::string>&)> onUsersUpdated;

    // Called to report short status/metrics text (shown in the GUI status bar).
    std::function<void(const std::string&)> onTelemetryUpdated;

    // Structured metrics for the GUI, alongside the original textual callback.
    std::function<void(const Telemetry&)> onStatsUpdated;
};
