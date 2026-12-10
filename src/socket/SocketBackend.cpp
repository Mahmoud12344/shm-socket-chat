// File:    src/socket/SocketBackend.cpp
// Owner:   Socket Team (Sockets Dev 1 & Dev 2)
// Purpose: Implements SocketBackend, gluing SocketServer/SocketClient to IChatBackend.
// Why:     Translates between raw socket lines and IChatBackend callbacks/structs.

#include "SocketBackend.h"

#include <ctime>
#include <iomanip>
#include <sstream>

bool SocketBackend::connectSession(const ConnectionConfig& config) {
    client_.onLineReceived = [this](const std::string& line) {
        const std::size_t separator = line.find(": ");
        const std::string sender = separator == std::string::npos ? "Unknown" : line.substr(0, separator);
        const std::string text = separator == std::string::npos ? line : line.substr(separator + 2);

        std::time_t now = std::time(nullptr);
        std::tm localTime{};
        localtime_r(&now, &localTime);
        std::ostringstream timestamp;
        timestamp << std::put_time(&localTime, "%H:%M:%S");

        if (onMessageReceived) {
            onMessageReceived({sender, text, timestamp.str(), false});
        }
    };

    if (config.isHost && !server_.start(config.port)) {
        lastError_ = server_.lastError();
        return false;
    }

    const std::string& ip = config.isHost ? std::string("127.0.0.1") : config.ip;
    if (client_.connectTo(ip, config.port, config.username)) {
        username_ = config.username;
        lastError_.clear();
        return true;
    }

    lastError_ = client_.lastError();
    if (config.isHost) {
        server_.stop();
    }
    return false;
}

// Sends `text` through client_.sendLine() as a formatted message line.
void SocketBackend::sendMessage(const std::string& text) {
    std::string line;
    line.reserve(username_.size() + 2 + text.size());
    line.append(username_).append(": ").append(text);
    client_.sendLine(line);
}

// Tears down the client connection and stops the server if this process was hosting.
void SocketBackend::disconnectSession() {
    client_.disconnect();
    server_.stop();
}

// Returns the human-readable error message from the last failed connectSession().
std::string SocketBackend::lastError() const {
    return lastError_;
}
