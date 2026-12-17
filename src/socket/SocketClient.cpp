#include "SocketClient.h"

#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <cstdint>
#include <exception>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
using Clock = std::chrono::steady_clock;
constexpr auto kOperationTimeout = std::chrono::seconds(3);
constexpr std::size_t kMaxLineBytes = 64 * 1024;

bool waitForSocket(int fd, short events, Clock::time_point deadline, std::string& error) {
    for (;;) {
        const auto remaining = deadline - Clock::now();
        if (remaining <= Clock::duration::zero()) {
            error = "Socket operation timed out";
            return false;
        }
        const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(remaining).count();
        pollfd descriptor{fd, events, 0};
        const int result = poll(&descriptor, 1, static_cast<int>(milliseconds + 1));
        if (result < 0 && errno == EINTR) continue;
        if (result < 0) {
            error = std::string("poll failed: ") + std::strerror(errno);
            return false;
        }
        if (result == 0) continue;
        if (descriptor.revents & POLLNVAL) {
            error = "Invalid socket descriptor";
            return false;
        }
        // A completed connect needs SO_ERROR checked even on POLLERR/POLLHUP.
        // A failed send will report its specific error on the next send call.
        if (descriptor.revents & (events | POLLERR | POLLHUP)) return true;
    }
}
}

SocketClient::~SocketClient() { disconnect(); }

bool SocketClient::connectTo(const std::string& ip, int port) {
    if (isConnected()) {
        setError("Already connected");
        return false;
    }
    disconnect();
    setError("");
    sockaddr_in address{};
    address.sin_family = AF_INET;
    const std::string host = ip == "localhost" ? "127.0.0.1" : ip;
    if (port < 1 || port > 65535 || inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
        setError("Use a valid IPv4 address or localhost, and a port between 1 and 65535");
        return false;
    }
    address.sin_port = htons(static_cast<std::uint16_t>(port));
    const int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        setError(std::string("socket failed: ") + std::strerror(errno));
        return false;
    }
    auto fail = [&](const std::string& error) {
        ::close(fd);
        setError(error);
        return false;
    };
    if (::connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        if (errno != EINPROGRESS && errno != EINTR)
            return fail(std::string("connect failed: ") + std::strerror(errno));
        std::string error;
        if (!waitForSocket(fd, POLLOUT, Clock::now() + kOperationTimeout, error)) return fail(error);
        int socketError = 0;
        socklen_t length = sizeof(socketError);
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &socketError, &length) < 0)
            return fail(std::string("getsockopt failed: ") + std::strerror(errno));
        if (socketError != 0) return fail(std::string("connect failed: ") + std::strerror(socketError));
    }
    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags & ~O_NONBLOCK) < 0)
        return fail(std::string("fcntl failed: ") + std::strerror(errno));

    socketFd_ = fd;
    stopRequested_ = false;
    connected_ = true;
    try {
        reader_ = std::thread(&SocketClient::readerLoop, this, fd);
    } catch (const std::exception& e) {
        disconnect();
        setError(e.what());
        return false;
    }
    return true;
}

bool SocketClient::trySendLine(const std::string& line, std::string& error) {
    error.clear();
    if (line.size() > kMaxLineBytes || line.find_first_of("\r\n") != std::string::npos ||
        line.find('\0') != std::string::npos) {
        error = "Send one text line of at most 65536 bytes without CR, LF or NUL characters";
        setError(error);
        return false;
    }
    if (!isConnected()) {
        error = "The socket is disconnected";
        setError(error);
        return false;
    }
    const std::string payload = line + '\n';
    const auto deadline = Clock::now() + kOperationTimeout;
    std::size_t offset = 0;
    while (offset < payload.size()) {
        if (Clock::now() >= deadline) { error = "Sending timed out"; break; }
        const auto count = ::send(socketFd_, payload.data() + offset, payload.size() - offset,
                                  MSG_NOSIGNAL | MSG_DONTWAIT);
        if (count > 0) { offset += static_cast<std::size_t>(count); continue; }
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (waitForSocket(socketFd_, POLLOUT, deadline, error)) continue;
            break;
        }
        error = count == 0 ? "Socket closed while sending" : std::string("send failed: ") + std::strerror(errno);
        break;
    }
    if (offset == payload.size()) return true;
    setError(error);
    connected_ = false;
    // A partially sent frame cannot be retried on this stream. Wake its reader
    // and let disconnect() retain ownership of joining/closing the descriptor.
    ::shutdown(socketFd_, SHUT_RDWR);
    return false;
}

void SocketClient::sendLine(const std::string& line) {
    std::string error;
    trySendLine(line, error);
}

void SocketClient::readerLoop(int fd) {
    std::string pending;
    std::string reason = "The server closed the connection";
    char chunk[4096];
    bool malformed = false;
    while (!stopRequested_) {
        const auto count = recv(fd, chunk, sizeof(chunk), 0);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) {
            if (count < 0) reason = std::string("recv failed: ") + std::strerror(errno);
            break;
        }
        pending.append(chunk, static_cast<std::size_t>(count));
        std::size_t delimiter;
        while ((delimiter = pending.find('\n')) != std::string::npos) {
            if (delimiter > kMaxLineBytes) { malformed = true; break; }
            std::string line = pending.substr(0, delimiter);
            pending.erase(0, delimiter + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.find('\0') != std::string::npos) { malformed = true; break; }
            if (onLineReceived) onLineReceived(line);
            if (stopRequested_) break;
        }
        if (pending.size() > kMaxLineBytes || pending.find('\0') != std::string::npos) malformed = true;
        if (malformed) { reason = "Server sent an oversized or invalid text frame"; break; }
    }
    connected_ = false;
    // Stop further traffic on malformed streams as well as EOF/error paths.
    ::shutdown(fd, SHUT_RDWR);
    if (!stopRequested_) {
        setError(reason);
        if (onDisconnected) onDisconnected(reason);
    }
}

void SocketClient::disconnect() {
    stopRequested_ = true;
    connected_ = false;
    if (socketFd_ >= 0) ::shutdown(socketFd_, SHUT_RDWR);
    if (reader_.joinable()) reader_.join();
    if (socketFd_ >= 0) {
        ::close(socketFd_);
        socketFd_ = -1;
    }
}

void SocketClient::setError(const std::string& error) {
    std::lock_guard lock(errorMutex_);
    lastError_ = error;
}

std::string SocketClient::lastError() const {
    std::lock_guard lock(errorMutex_);
    return lastError_;
}
