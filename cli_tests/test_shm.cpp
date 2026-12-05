// File:    cli_tests/test_shm.cpp
// Owner:   SHM Team
// Purpose: Minimal terminal test runner for ShmBackend.
// Why:     Lets the SHM team compile, run, and debug shared memory IPC from two
//          terminals on the same machine without needing Qt6 or the GUI.

#include "ShmBackend.h"
#include <iostream>
#include <string>

// Connects a ShmBackend session, prints incoming messages to stdout, and reads
// outgoing chat lines from stdin until the user types `/quit` or closes input.
int main() {
    ShmBackend backend;
    backend.onMessageReceived = [](const ChatMessage& msg) {
        std::cout << "[" << msg.timestamp << "] " << msg.sender << ": " << msg.text << "\n";
    };

    ConnectionConfig config;
    config.username = "cli_shm_user";
    config.shmKey = "/os_chat_shm";
    config.semName = "/os_chat_sem";
    config.createIfMissing = true;

    if (!backend.connectSession(config)) {
        std::cout << "ShmBackend connect failed: " << backend.lastError() << "\n";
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
