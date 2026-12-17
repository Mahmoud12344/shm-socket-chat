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
int main(int argc, char** argv) {
    if (argc != 1 && argc != 3) {
        std::cerr << "Usage: test_shm [shm-key semaphore-name]\n";
        return 2;
    }
    ShmBackend backend;
    backend.onMessageReceived = [](const ChatMessage& msg) {
        std::cout << "[" << msg.timestamp << "] " << msg.sender << ": " << msg.text << "\n";
    };

    ConnectionConfig config;
    config.username = "cli_shm_user";
    config.shmKey = argc == 3 ? argv[1] : "/os_chat_shm";
    config.semName = argc == 3 ? argv[2] : "/os_chat_sem";
    config.createIfMissing = true;

    if (!backend.connectSession(config)) {
        std::cerr << "ShmBackend connect failed: " << backend.lastError() << "\n";
        return 1;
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
