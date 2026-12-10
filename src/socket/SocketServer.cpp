// File:    src/socket/SocketServer.cpp
// Owner:   Sockets Dev 1
// Purpose: Implements the multithreaded TCP chat server (currently a safe stub).
// Why:     Keeps the project compiling and runnable while server logic is built.

#include "SocketServer.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

SocketServer::~SocketServer()
{
    stop();
}

// Starts the TCP listening socket on `port` and begins accepting clients.
bool SocketServer::start(int port)
{
    if (running_.load())
    {
        lastError_ = "Server is already running.";
        return false;
    }

    if (port <= 0 || port > 65535)
    {
        lastError_ = "Port must be between 1 and 65535.";
        return false;
    }

    serverFd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd_ < 0)
    {
        lastError_ = std::string("socket() failed :  ") + std::strerror(errno);
        return false;
    }

    int opt = 1;
    setsockopt(serverFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(serverFd_, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
    {
        int err = errno;
        close(serverFd_);
        serverFd_ = -1;

        if (errno == EADDRINUSE)
        {
            lastError_ = "Port " + std::to_string(port) + " is already in use.";
        }
        else if (errno == EACCES)
        {
            lastError_ = "Permission denied for port " + std::to_string(port) + " (ports < 1024 require root).";
        }
        else
        {
            lastError_ = std::string("bind() failed: ") + std::strerror(err);
        }
        return false;
    }

    if (listen(serverFd_, SOMAXCONN) < 0)
    {
        lastError_ = std::string("listen Failed : ") + std::strerror(errno);
        close(serverFd_);
        serverFd_ = -1;
        return false;
    }

    running_.store(true);

    acceptThread_ = std::thread(&SocketServer::acceptLoop, this);
    return true;
}
void SocketServer::acceptLoop()
{
    while (running_.load())
    {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof clientAddr;
        int clientFd = accept(serverFd_, reinterpret_cast<sockaddr *>(&clientAddr), &clientLen);

        if (clientFd < 0)
        {
            if (!running_.load())
            {
                break;
            }
            if (errno == EINTR)
            {
                continue;
            }
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(clientsMutex_);
            clients_.push_back(clientFd);
        }
        clientThreads_.emplace_back([this, clientFd]()
                                    { handleClient(clientFd); });
    }
}
void SocketServer::handleClient(int clientFd)
{
    constexpr size_t KBufferSize = 4096;
    char chunk[KBufferSize];
    std::string pending;

    while (running_.load())
    {
        ssize_t bytesRead = recv(clientFd, chunk, sizeof chunk, 0);

        if (bytesRead <= 0)
        {
            break;
        }

        pending.append(chunk, static_cast<size_t>(bytesRead));
        size_t newLinePos = 0;
        while ((newLinePos = pending.find('\n')) != std::string::npos)
        {
            std::string line = pending.substr(0, newLinePos + 1);
            pending.erase(0, newLinePos + 1);
            broadcast(line);
        }
    }
    removeClient(clientFd);
    close(clientFd);
}

// Broadcasts `line` (terminated with '\n') to every connected client socket.
void SocketServer::broadcast(const std::string &line)
{
    std::lock_guard<std::mutex> broadcastLock(broadcastMutex_);
    std::string payload = line;
    if (payload.empty() || payload.back() != '\n')
    {
        payload.push_back('\n');
    }
    std::vector<int> targets;
    {
        std::lock_guard<std::mutex> lock(clientsMutex_);
        targets = clients_;
    }
    for (int fd : targets)
    {
        sendAll(fd, payload.data(), payload.size());
    }
}
bool SocketServer::sendAll(int fd, const char *data, size_t len)
{
    size_t totalSent = 0;
    while (totalSent < len)
    {
        ssize_t n = send(fd, data + totalSent, len - totalSent, MSG_NOSIGNAL);
        if (n <= 0)
        {
            if (n < 0 && errno == EINTR)
            {
                continue;
            }
            return false;
        }
        totalSent += static_cast<size_t>(n);
    }
    return true;
}

// Gracefully shuts down the server and cleans up all threads and sockets.
void SocketServer::stop()
{
    // Atomic exchange ensures stop() is idempotent (safe to call multiple times).
    if (!running_.exchange(false))
    {
        return;
    }

    // 1. Unblock accept() in acceptThread_.
    if (serverFd_ >= 0)
    {
        shutdown(serverFd_, SHUT_RDWR);
        close(serverFd_);
        serverFd_ = -1;
    }

    // 2. Wait for acceptThread_ to exit so no new client threads can be spawned.
    if (acceptThread_.joinable())
    {
        acceptThread_.join();
    }

    // 3. Unblock recv() in every active client handler thread.
    {
        std::lock_guard<std::mutex> lock(clientsMutex_);
        for (int fd : clients_)
        {
            shutdown(fd, SHUT_RDWR);
        }
    }

    // 4. Join all client worker threads cleanly.
    for (auto &t : clientThreads_)
    {
        if (t.joinable())
        {
            t.join();
        }
    }
    clientThreads_.clear();

    // 5. Ensure no leftover fds remain.
    {
        std::lock_guard<std::mutex> lock(clientsMutex_);
        clients_.clear();
    }
}
void SocketServer::removeClient(int clientFd)
{
    std::lock_guard<std::mutex> lock(clientsMutex_);
    auto it = std::find(clients_.begin(), clients_.end(), clientFd);
    if (it != clients_.end())
    {
        clients_.erase(it);
    }
}
// Returns the human-readable error string from the most recent failed start().
std::string SocketServer::lastError() const
{
    return lastError_;
}
