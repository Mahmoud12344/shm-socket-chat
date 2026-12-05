// File:    src/socket/SocketClient.cpp
// Owner:   Sockets Dev 2
// Purpose: Implements the TCP client and background reader (currently a safe stub).
// Why:     Keeps the project compiling and runnable while client logic is built.

#include "SocketClient.h"

// Connects to the TCP server at `ip`:`port` and starts the background reader thread.
// TODO(Sockets Dev 2):
// 1. Create socket(AF_INET, SOCK_STREAM, 0), parse `ip` via inet_pton(), and connect().
// 2. Send `username` handshake and launch a background reader std::thread calling onLineReceived.
bool SocketClient::connectTo(const std::string& ip, int port, const std::string& username) {
    (void)ip;
    (void)port;
    (void)username;
    lastError_ = "SocketClient not implemented yet";
    return false;
}

// Sends a single outgoing message line over the TCP socket.
// TODO(Sockets Dev 2): Ensure `line` ends with '\n' and send() all bytes safely.
void SocketClient::sendLine(const std::string& line) {
    (void)line;
}

// Closes the client socket and waits for the reader thread to finish.
// TODO(Sockets Dev 2): Set stop flag, shutdown()/close() socket to unblock recv(), and join().
void SocketClient::disconnect() {
}

// Returns the human-readable error string from the most recent failed connectTo().
std::string SocketClient::lastError() const {
    return lastError_;
}
