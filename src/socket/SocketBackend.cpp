// File:    src/socket/SocketBackend.cpp
// Owner:   Socket Team (Sockets Dev 1 & Dev 2)
// Purpose: Implements SocketBackend, gluing SocketServer/SocketClient to IChatBackend.
// Why:     Translates between raw socket lines and IChatBackend callbacks/structs.

#include "SocketBackend.h"

// Starts hosting (if config.isHost is true) and connects to the chat server.
// TODO(Socket Team):
// 1. If config.isHost, call server_.start(config.port) and connect client_ to 127.0.0.1.
// 2. Otherwise call client_.connectTo(config.ip, config.port, config.username).
// 3. Hook client_.onLineReceived to parse lines, stamp local time, and invoke onMessageReceived.
bool SocketBackend::connectSession(const ConnectionConfig& config) {
    (void)config;
    lastError_ = "Sockets backend not implemented yet";
    return false;
}

// Sends `text` through client_.sendLine() as a formatted message line.
// TODO(Socket Team): Encode sender + text into a wire line and call client_.sendLine().
void SocketBackend::sendMessage(const std::string& text) {
    (void)text;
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
