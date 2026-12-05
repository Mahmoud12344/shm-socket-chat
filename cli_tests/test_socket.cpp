// File:    cli_tests/test_socket.cpp
// Owner:   Socket Team
// Purpose: Minimal terminal test runner for SocketBackend.
// Why:     Lets the Socket team compile, run, and debug networking from two
//          terminals without needing Qt6 or the GUI.

#include "SocketBackend.h"
#include <iostream>
#include <string>

// Connects a SocketBackend session, prints incoming messages to stdout, and reads
// outgoing chat lines from stdin until the user types `/quit` or closes input.
int main() {
    SocketBackend backend;
    backend.onMessageReceived = [](const ChatMessage& msg) {
        std::cout << "[" << msg.timestamp << "] " << msg.sender << ": " << msg.text << "\n";
    };

    ConnectionConfig config;
    config.username = "cli_socket_user";
    config.isHost = true;
    config.ip = "127.0.0.1";
    config.port = 8080;

    if (!backend.connectSession(config)) {
        std::cout << "SocketBackend connect failed: " << backend.lastError() << "\n";
        return 0;
    }

    std::string line;
    while (std::getline(std::cin, line)) {
        if (line == "/quit") {
            break;
        }
        backend.sendMessage(line);
    }

    backend.disconnectSession();
    return 0;
}
