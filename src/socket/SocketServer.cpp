#include "SocketServer.h"
#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <ifaddrs.h>
#include <net/if.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
constexpr std::size_t kMaxLineBytes = 65536;

std::optional<std::string> reportedName(const std::string& line) {
    const auto separator = line.find(": ");
    if (separator == std::string::npos || separator == 0 || separator > 31) return std::nullopt;
    const auto name = line.substr(0, separator);
    for (unsigned char c : name) if (c < 0x20 || c == 0x7f) return std::nullopt;
    return name;
}

void discoverAddresses(ServerSnapshot& state) {
    if (!state.running || state.config.bindAddress != "0.0.0.0") return;
    ifaddrs* interfaces = nullptr;
    if (getifaddrs(&interfaces) < 0) {
        state.addressDiscoveryError = std::strerror(errno);
        return;
    }
    for (auto* entry = interfaces; entry; entry = entry->ifa_next) {
        if (!entry->ifa_addr || entry->ifa_addr->sa_family != AF_INET ||
            !(entry->ifa_flags & IFF_UP) || (entry->ifa_flags & IFF_LOOPBACK)) continue;
        char address[INET_ADDRSTRLEN];
        const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(entry->ifa_addr);
        if (inet_ntop(AF_INET, &ipv4->sin_addr, address, sizeof(address)))
            state.lanAddresses.push_back({entry->ifa_name, address});
    }
    freeifaddrs(interfaces);
}
}

SocketServer::~SocketServer() { stop(); }

void SocketServer::publish(ServerEvent::Kind kind, std::uint64_t client, const std::string& text) const {
    if (onEvent) onEvent({kind, std::chrono::system_clock::now(), client, text});
}

bool SocketServer::failStart(const std::string& error) {
    {
        std::lock_guard lock(stateMutex_);
        if (serverFd_ >= 0) ::close(serverFd_);
        serverFd_ = -1;
        state_.listenFd = -1;
        lastError_ = error;
    }
    publish(ServerEvent::Kind::Error, 0, error);
    return false;
}

bool SocketServer::start(int port) {
    ServerConfig config;
    config.port = port;
    return start(config);
}

bool SocketServer::start(const ServerConfig& config) {
    if (running_) {
        { std::lock_guard lock(stateMutex_); lastError_ = "Server is already running"; }
        publish(ServerEvent::Kind::Error, 0, "Server is already running");
        return false;
    }
    stop();
    if (config.port < 1 || config.port > 65535 ||
        (config.bindAddress != "0.0.0.0" && config.bindAddress != "127.0.0.1"))
        return failStart("Choose all interfaces or localhost, and a port between 1 and 65535");

    for (unsigned char c : config.displayName)
        if (c < 0x20 || c == 0x7f) return failStart("Server display names cannot contain control characters");
    const int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    { std::lock_guard lock(stateMutex_); serverFd_ = fd; }

    if (fd < 0) return failStart(std::string("socket failed: ") + std::strerror(errno));
    int reuse = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0)
        return failStart(std::string("SO_REUSEADDR failed: ") + std::strerror(errno));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<std::uint16_t>(config.port));
    inet_pton(AF_INET, config.bindAddress.c_str(), &address.sin_addr);
    if (bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        const int error = errno;
        if (error == EADDRINUSE) return failStart("Port " + std::to_string(config.port) + " is already in use");
        return failStart(std::string("bind failed: ") + std::strerror(error));
    }
    if (listen(fd, SOMAXCONN) < 0) return failStart(std::string("listen failed: ") + std::strerror(errno));
    socklen_t length = sizeof(reuse);
    getsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, &length);
    {
        std::lock_guard lock(stateMutex_);
        const auto nextRun = state_.runId + 1;
        state_ = {};
        state_.runId = nextRun;
        state_.config = config;
        state_.startedAt = std::chrono::steady_clock::now();
        state_.observedAt = state_.startedAt;
        state_.listenFd = fd;
        state_.reuseAddress = reuse;
        state_.listenBacklog = SOMAXCONN;
        lastError_.clear();
        running_ = true;
    }
    publish(ServerEvent::Kind::Started, 0, "Listening on " + config.bindAddress + ":" + std::to_string(config.port));
    try {
        acceptThread_ = std::thread(&SocketServer::acceptLoop, this, fd);
    } catch (const std::exception &error) {
        stop();
        return failStart(error.what());
    }
    return true;
}

void SocketServer::reapFinishedClients() {
    std::vector<std::unique_ptr<Client>> finished;
    {
        std::lock_guard lock(stateMutex_);
        for (auto it = clients_.begin(); it != clients_.end();) {
            if (it->second->finished) {
                finished.push_back(std::move(it->second));
                it = clients_.erase(it);
            } else ++it;
        }
    }
    for (auto& client : finished) if (client->thread.joinable()) client->thread.join();
}

void SocketServer::acceptLoop(int listenFd) {
    while (running_) {
        reapFinishedClients();
        sockaddr_in address{};
        socklen_t length = sizeof(address);
        const int fd = accept(listenFd, reinterpret_cast<sockaddr*>(&address), &length);
        if (fd < 0) {
            if (!running_) break;
            if (errno == EINTR) continue;
            publish(ServerEvent::Kind::Error, 0, std::string("accept failed: ") + std::strerror(errno));
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        char ip[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &address.sin_addr, ip, sizeof(ip));
        auto client = std::make_unique<Client>();
        client->fd = fd;
        client->info.address = ip;
        client->info.port = ntohs(address.sin_port);
        client->info.connectedAt = std::chrono::steady_clock::now();
        client->info.socketFd = fd;
        int bufferBytes = 0;
        length = sizeof(bufferBytes);
        if (getsockopt(fd, SOL_SOCKET, SO_SNDBUF, &bufferBytes, &length) == 0)
            client->info.sendBufferBytes = bufferBytes;
        length = sizeof(bufferBytes);
        if (getsockopt(fd, SOL_SOCKET, SO_RCVBUF, &bufferBytes, &length) == 0)
            client->info.receiveBufferBytes = bufferBytes;
        std::uint64_t id;
        {
            std::lock_guard lock(stateMutex_);
            id = nextClientId_++;
            client->info.id = id;
            clients_.emplace(id, std::move(client));
        }
        publish(ServerEvent::Kind::Connected, id, "Connected " + std::string(ip) + ":" + std::to_string(ntohs(address.sin_port)));
        try {
            std::lock_guard lock(stateMutex_);
            auto* record = clients_.at(id).get();
            record->thread = std::thread(&SocketServer::handleClient, this, record);
        } catch (const std::exception& error) {
            {
                // The new client may already be in a broadcaster's target list.
                std::lock_guard broadcastLock(broadcastMutex_);
                std::lock_guard stateLock(stateMutex_);
                clients_.erase(id);
                ::close(fd);
            }
            publish(ServerEvent::Kind::Error, id, error.what());
        }
    }
}

void SocketServer::handleClient(Client* client) {
    const int fd = client->fd;
    const auto id = client->info.id;
    std::string pending;
    std::string reason = "Peer closed the connection";
    char chunk[4096];
    bool invalid = false;
    while (running_) {
        const auto count = recv(fd, chunk, sizeof(chunk), 0);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) {
            if (count < 0) reason = std::string("recv failed: ") + std::strerror(errno);
            break;
        }
        { std::lock_guard lock(stateMutex_); state_.bytesReceived += count; }
        pending.append(chunk, static_cast<std::size_t>(count));
        std::size_t newline;
        while ((newline = pending.find('\n')) != std::string::npos) {
            if (newline > kMaxLineBytes) { invalid = true; break; }
            const auto line = pending.substr(0, newline + 1);
            pending.erase(0, newline + 1);
            if (line.find('\0') != std::string::npos) { invalid = true; break; }
            {
                std::lock_guard lock(stateMutex_);
                ++state_.receivedMessages;
                if (auto name = reportedName(line)) client->info.reportedUsername = std::move(name);
            }
            publish(ServerEvent::Kind::Received, id, "Received " + std::to_string(line.size()) + " bytes: " + line.substr(0, std::min<std::size_t>(line.size() - 1, 160)));
            broadcast(line, id);
        }
        if (pending.size() > kMaxLineBytes || pending.find('\0') != std::string::npos) invalid = true;
        if (invalid) { reason = "Oversized or invalid text frame"; publish(ServerEvent::Kind::Error, id, reason); break; }
    }
    {
        // Keep a broadcaster's descriptor snapshot valid until it has sent to
        // every target. Client IDs remain unique even when descriptors are reused.
        std::lock_guard broadcastLock(broadcastMutex_);
        std::lock_guard stateLock(stateMutex_);
        if (client->info.disconnectRequested) reason = "Disconnected by administrator";
        else if (!running_) reason = "Server stopped";
        ::close(fd);
        client->fd = -1;
        client->finished = true;
    }
    publish(ServerEvent::Kind::Disconnected, id, reason);
}

bool SocketServer::sendAll(int fd, const char* data, std::size_t length, std::size_t& sent, std::string& error) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    sent = 0;
    while (sent < length) {
        if (std::chrono::steady_clock::now() >= deadline) { error = "Send timed out"; return false; }
        const auto count = send(fd, data + sent, length - sent, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (count > 0) { sent += static_cast<std::size_t>(count); continue; }
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
            if (left <= 0) continue;
            pollfd ready{fd, POLLOUT, 0};
            const int result = poll(&ready, 1, static_cast<int>(left + 1));
            if (result >= 0 || errno == EINTR) continue;
        }
        error = std::string("send failed: ") + std::strerror(errno);
        return false;
    }
    return true;
}

void SocketServer::broadcast(const std::string& line, std::uint64_t sourceClient) {
    std::string payload = line;
    if (payload.empty() || payload.back() != '\n') payload.push_back('\n');
    std::vector<std::pair<std::uint64_t, int>> targets;
    std::vector<std::pair<std::uint64_t, std::string>> failures;
    std::size_t delivered = 0;
    {
        std::lock_guard broadcastLock(broadcastMutex_);
        {
            std::lock_guard lock(stateMutex_);
            for (const auto& [id, client] : clients_)
                if (client->fd >= 0 && !client->info.disconnectRequested) targets.emplace_back(id, client->fd);
        }
        for (const auto& [id, fd] : targets) {
            std::size_t bytes;
            std::string error;
            const bool ok = sendAll(fd, payload.data(), payload.size(), bytes, error);
            {
                std::lock_guard lock(stateMutex_);
                state_.bytesSent += bytes;
                if (ok) { ++state_.deliveries; ++delivered; }
                else ++state_.failedWrites;
            }
            if (!ok) {
                ::shutdown(fd, SHUT_RDWR);
                failures.emplace_back(id, error);
            }
        }
        if (delivered) { std::lock_guard lock(stateMutex_); ++state_.broadcastMessages; }
    }
    for (const auto& [id, error] : failures) publish(ServerEvent::Kind::Error, id, error);
    publish(ServerEvent::Kind::Broadcast, sourceClient, "Broadcast to " + std::to_string(delivered) + "/" + std::to_string(targets.size()) + " clients");
}

bool SocketServer::disconnectClient(std::uint64_t id) {
    {
        std::lock_guard lock(stateMutex_);
        auto it = clients_.find(id);
        if (it == clients_.end() || it->second->fd < 0 || it->second->info.disconnectRequested) return false;
        it->second->info.disconnectRequested = true;
        ::shutdown(it->second->fd, SHUT_RDWR);
    }
    return true;
}

void SocketServer::stop() {
    running_ = false;
    int fd;
    { std::lock_guard lock(stateMutex_); fd = serverFd_; }
    if (fd < 0 && !acceptThread_.joinable()) return;
    if (fd >= 0) ::shutdown(fd, SHUT_RDWR);
    if (acceptThread_.joinable()) acceptThread_.join();
    std::vector<std::unique_ptr<Client>> remaining;
    {
        std::lock_guard lock(stateMutex_);
        if (serverFd_ >= 0) ::close(serverFd_);
        serverFd_ = -1;
        state_.listenFd = -1;
        for (auto& [id, client] : clients_) {
            if (client->fd >= 0) ::shutdown(client->fd, SHUT_RDWR);
            remaining.push_back(std::move(client));
        }
        clients_.clear();
    }
    for (auto& client : remaining) if (client->thread.joinable()) client->thread.join();
    { std::lock_guard lock(stateMutex_); state_.observedAt = std::chrono::steady_clock::now(); }
    publish(ServerEvent::Kind::Stopped, 0, "Server stopped; all client handlers joined");
}

ServerSnapshot SocketServer::snapshot() const {
    ServerSnapshot result;
    {
        std::lock_guard lock(stateMutex_);
        result = state_;
        result.running = running_;
        if (result.running) result.observedAt = std::chrono::steady_clock::now();
        for (const auto& [id, client] : clients_) if (client->fd >= 0) result.clients.push_back(client->info);
    }
    discoverAddresses(result);
    return result;
}

std::string SocketServer::lastError() const {
    std::lock_guard lock(stateMutex_);
    return lastError_;
}
