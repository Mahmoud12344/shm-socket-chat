// File:    src/socket/SocketBackend.h
// Owner:   Socket Team (Sockets Dev 1 & Dev 2)
// Purpose: Declares SocketBackend, the IChatBackend adapter for TCP sockets.
// Why:     Combines SocketServer (when hosting) and SocketClient behind the single
//          IChatBackend interface so MainWindow never touches sockets directly.

#pragma once
#include "IChatBackend.h"
#include "SocketClient.h"
#include "SocketServer.h"
#include <string>

// Implements IChatBackend using TCP sockets + multithreading.
class SocketBackend : public IChatBackend {
public:
    // Starts a host server (if config.isHost) and/or connects the TCP client.
    bool connectSession(const ConnectionConfig& config) override;

    // Formats and sends a user chat message over the active socket connection.
    void sendMessage(const std::string& text) override;

    // Disconnects the client and stops the server (if hosting).
    void disconnectSession() override;

    // Returns why connectSession() failed, if it returned false.
    std::string lastError() const override;

private:
    SocketServer server_;
    SocketClient client_;
    std::string username_;
    std::string lastError_;
};
