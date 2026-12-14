// File:    src/socket/SocketServer.h
// Owner:   Sockets Dev 1
// Purpose: Declares the multithreaded TCP chat server class.
// Why:     Isolates server socket/accept/broadcast code in its own file so Dev 1
//          can build the host logic without causing git conflicts with Dev 2.

#pragma once
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Accepts incoming TCP chat clients on a listening port and broadcasts each
// received message line to every connected client.
class SocketServer
{
public:
    // Starts listening on `port` and launches a background accept thread.
    // Returns true on success, or false with a reason in lastError().
    ~SocketServer(); // Calls stop() so joinable threads don't trigger std::terminate
    bool start(int port);

    // Sends a single formatted line to all currently connected clients (thread-safe).
    void broadcast(const std::string &line);

    // Closes all client/listening sockets and joins all server worker threads.
    void stop();

    // Returns the last error message set when start() fails.
    std::string lastError() const;

private:
    void acceptLoop();
    void handleClient(int clientFd);
    void removeClient(int clientFd);
    bool sendAll(int fd, const char* data, size_t len);

    std::string lastError_;
    int serverFd_ = -1;
    std::atomic<bool> running_{false};
    std::thread acceptThread_;
    std::vector<std::thread> clientThreads_;
    std::mutex clientsMutex_;
    std::mutex broadcastMutex_;
    std::vector<int> clients_;
};
