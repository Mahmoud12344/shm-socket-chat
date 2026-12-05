// File:    src/socket/SocketServer.h
// Owner:   Sockets Dev 1
// Purpose: Declares the multithreaded TCP chat server class.
// Why:     Isolates server socket/accept/broadcast code in its own file so Dev 1
//          can build the host logic without causing git conflicts with Dev 2.

#pragma once
#include <string>

// Accepts incoming TCP chat clients on a listening port and broadcasts each
// received message line to every connected client.
class SocketServer {
public:
    // Starts listening on `port` and launches a background accept thread.
    // Returns true on success, or false with a reason in lastError().
    bool start(int port);

    // Sends a single formatted line to all currently connected clients (thread-safe).
    void broadcast(const std::string& line);

    // Closes all client/listening sockets and joins all server worker threads.
    void stop();

    // Returns the last error message set when start() fails.
    std::string lastError() const;

private:
    std::string lastError_;
};
