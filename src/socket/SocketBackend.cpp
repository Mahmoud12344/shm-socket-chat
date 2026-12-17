#include "SocketBackend.h"
#include <ctime>

SocketBackend::~SocketBackend() { disconnectSession(); }

bool SocketBackend::connectSession(const ConnectionConfig& config) {
    if (isConnected()) { lastError_ = "Already connected"; return false; }
    disconnectSession();
    const auto first = config.username.find_first_not_of(" \t\r\n");
    const auto last = config.username.find_last_not_of(" \t\r\n");
    const std::string username = first == std::string::npos ? std::string()
        : config.username.substr(first, last - first + 1);
    if (username.empty() || username.size() > 31 ||
        config.username.find_first_of("\r\n") != std::string::npos ||
        config.username.find('\0') != std::string::npos || config.username.find(": ") != std::string::npos) {
        lastError_ = "Use a display name of 1–31 UTF-8 bytes without CR, LF, NUL or ': '";
        return false;
    }
    username_ = username;
    stats_ = {};
    stats_.detail = "TCP line broadcast · Use distinct display names; participant information is unavailable";
    client_.onLineReceived = [this](const std::string& line) { handleLine(line); };
    client_.onDisconnected = [this](const std::string& reason) {
        if (onConnectionLost) onConnectionLost(reason);
    };
    if (config.isHost) {
        if (!server_.start(config.port)) { lastError_ = server_.lastError(); return false; }
        hosting_ = true;
    }
    if (!client_.connectTo(config.isHost ? "127.0.0.1" : config.ip, config.port)) {
        lastError_ = client_.lastError();
        disconnectSession();
        return false;
    }
    lastError_.clear();
    // A peer can send immediately after connect, so reader emissions and this
    // initial snapshot use the same lock. Callbacks only enqueue GUI events.
    std::lock_guard lock(statsMutex_);
    if (onStatsUpdated) onStatsUpdated(stats_);
    return true;
}

bool SocketBackend::trySendMessage(const std::string& text, std::string& error) {
    error.clear();
    if (text.empty() || text.size() > 1000 || text.find_first_of("\r\n") != std::string::npos ||
        text.find('\0') != std::string::npos) {
        error = "Messages must contain 1–1000 UTF-8 bytes without CR, LF or NUL";
        return false;
    }
    if (!client_.trySendLine(username_ + ": " + text, error)) return false;
    std::lock_guard lock(statsMutex_);
    ++stats_.messagesSent;
    if (onStatsUpdated) onStatsUpdated(stats_);
    return true;
}

void SocketBackend::sendMessage(const std::string& text) { trySendMessage(text, lastError_); }

void SocketBackend::handleLine(const std::string& line) {
    const auto separator = line.find(": ");
    ChatMessage message;
    message.sender = separator == std::string::npos ? "Unknown" : line.substr(0, separator);
    if (message.sender.empty()) message.sender = "Unknown";
    message.text = separator == std::string::npos ? line : line.substr(separator + 2);
    // The existing protocol identifies a sender by its display-name prefix.
    message.ownWrite = message.sender == username_;
    const auto time = std::chrono::system_clock::to_time_t(message.observedAt);
    std::tm local{};
    localtime_r(&time, &local);
    char stamp[16];
    std::strftime(stamp, sizeof(stamp), "%H:%M:%S", &local);
    message.timestamp = stamp;
    if (onMessageReceived) onMessageReceived(message);
    if (!message.ownWrite) {
        std::lock_guard lock(statsMutex_);
        ++stats_.messagesReceived;
        if (onStatsUpdated) onStatsUpdated(stats_);
    }
}

void SocketBackend::disconnectSession() {
    // Join before username, metrics, or callbacks can be changed or destroyed.
    client_.disconnect();
    if (hosting_) {
        server_.stop();
        hosting_ = false;
    }
}
