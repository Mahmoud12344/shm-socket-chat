// File:    src/socket/SocketServer.cpp
// Owner:   Sockets Dev 1
// Purpose: Implements the multithreaded TCP chat server (currently a safe stub).
// Why:     Keeps the project compiling and runnable while server logic is built.

#include "SocketServer.h"

// Starts the TCP listening socket on `port` and begins accepting clients.
// TODO(Sockets Dev 1):
// 1. Create socket(AF_INET, SOCK_STREAM, 0) and set SO_REUSEADDR with setsockopt().
// 2. bind() to INADDR_ANY and htons(port), then call listen().
// 3. Start an accept std::thread that spawns one std::thread per connected client.
bool SocketServer::start(int port) {
    (void)port;
    lastError_ = "SocketServer not implemented yet";
    return false;
}

// Broadcasts `line` (terminated with '\n') to every connected client socket.
// TODO(Sockets Dev 1): Lock the client-list std::mutex and send() `line` to each fd.
void SocketServer::broadcast(const std::string& line) {
    (void)line;
}

// Gracefully shuts down the server and cleans up all threads and sockets.
// TODO(Sockets Dev 1): Set stop flag, shutdown()/close() sockets, and join() threads.
void SocketServer::stop() {
}

// Returns the human-readable error string from the most recent failed start().
std::string SocketServer::lastError() const {
    return lastError_;
}
