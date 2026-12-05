// File:    include/IChatBackend.h
// Owner:   Whole Team (frozen on Day 1 — changes require team agreement)
// Purpose: Defines the shared data structs and abstract IChatBackend interface.
// Why:     Decouples the Qt6 GUI from Sockets and Shared Memory so all 3 sub-teams
//          can code independently and swap backends without changing UI code.

#pragma once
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

    // Shared memory mode fields
    std::string shmKey = "/os_chat_shm";
    std::string semName = "/os_chat_sem";
    std::size_t bufferSize = 4096;
    bool createIfMissing = true;
};

// Represents one chat line or system notification displayed in the chat window.
struct ChatMessage {
    std::string sender;
    std::string text;
    std::string timestamp;
    bool isSystem = false;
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

    // Sends a plain text chat message to the active session.
    virtual void sendMessage(const std::string& text) = 0;

    // Gracefully leaves the session, closes OS handles, and joins worker threads.
    virtual void disconnectSession() = 0;

    // Returns a human-readable error message describing why connectSession() failed.
    virtual std::string lastError() const = 0;   // human-readable reason if connectSession failed

    // Backend -> UI (called from worker threads)
    // Backends invoke these from background threads; GUI must forward them to the UI thread (Qt::QueuedConnection).
    // RULE: set these BEFORE calling connectSession() and never change them afterwards.

    // Called whenever a chat or system message arrives for display.
    std::function<void(const ChatMessage&)> onMessageReceived;

    // Called whenever the list of currently online usernames changes.
    std::function<void(const std::vector<std::string>&)> onUsersUpdated;

    // Called to report short status/metrics text (shown in the GUI status bar).
    std::function<void(const std::string&)> onTelemetryUpdated;
};
