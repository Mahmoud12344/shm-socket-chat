// File:    cli_tests/test_socket.cpp
// Owner:   Socket Team
// Purpose: Small command-line smoke test for SocketServer.

#include "SocketServer.h"

#include <arpa/inet.h>
#include <chrono>
#include <iostream>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace {

int connectClient(int port) {
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<uint16_t>(port));
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
    if (connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

bool receiveLine(int fd, std::string& line) {
    pollfd pollFd{fd, POLLIN, 0};
    if (poll(&pollFd, 1, 2000) <= 0) {
        return false;
    }

    char byte = '\0';
    while (recv(fd, &byte, 1, 0) == 1) {
        line += byte;
        if (byte == '\n') {
            return true;
        }
    }
    return false;
}

} // namespace

int main() {
    SocketServer server;
    int port = 38080;
    while (port <= 38100 && !server.start(port)) {
        ++port;
    }
    if (port > 38100) {
        std::cerr << "FAIL: could not start server: " << server.lastError() << '\n';
        return 1;
    }

    const int sender = connectClient(port);
    const int receiver = connectClient(port);
    if (sender < 0 || receiver < 0) {
        std::cerr << "FAIL: client connection failed\n";
        if (sender >= 0) close(sender);
        if (receiver >= 0) close(receiver);
        server.stop();
        return 1;
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const std::string message = "cli_sender: server smoke test\n";
    if (send(sender, message.data(), message.size(), 0) != static_cast<ssize_t>(message.size())) {
        std::cerr << "FAIL: send failed\n";
        close(sender);
        close(receiver);
        server.stop();
        return 1;
    }

    std::string received;
    const bool passed = receiveLine(receiver, received) && received == message;
    close(sender);
    close(receiver);
    server.stop();

    if (!passed) {
        std::cerr << "FAIL: expected broadcast '" << message << "', received '" << received << "'\n";
        return 1;
    }

    std::cout << "PASS: SocketServer broadcast works on port " << port << '\n';
    return 0;
}
