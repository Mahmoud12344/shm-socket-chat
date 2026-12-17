#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

// Lifecycle/send calls are serialized by the caller. Callbacks run on the
// reader thread and stay fixed until disconnect() joins it. Never reenter the
// client from a callback; queue lifecycle work on the owning room worker.
class SocketClient {
public:
    SocketClient() = default;
    ~SocketClient();
    SocketClient(const SocketClient&) = delete;
    SocketClient& operator=(const SocketClient&) = delete;

    bool connectTo(const std::string& ip, int port);
    // Supply one logical line, without CR/LF. The client appends its delimiter.
    bool trySendLine(const std::string& line, std::string& error);
    void sendLine(const std::string& line);
    void disconnect();
    bool isConnected() const { return connected_.load(); }
    std::string lastError() const;

    std::function<void(const std::string&)> onLineReceived;
    std::function<void(const std::string&)> onDisconnected;

private:
    void readerLoop(int fd);
    void setError(const std::string& error);

    // Only lifecycle calls close this descriptor, after the reader has joined.
    int socketFd_ = -1;
    std::atomic<bool> connected_{false};
    std::atomic<bool> stopRequested_{true};
    std::thread reader_;
    mutable std::mutex errorMutex_;
    std::string lastError_;
};
