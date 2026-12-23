#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

struct ServerConfig {
    std::string displayName;
    std::string bindAddress = "0.0.0.0";
    int port = 8080;
};

struct ServerClientInfo {
    std::uint64_t id = 0;
    std::string address;
    int port = 0;
    // The legacy protocol supplies a message prefix, never an authenticated identity.
    std::optional<std::string> reportedUsername;
    std::chrono::steady_clock::time_point connectedAt;
    bool disconnectRequested = false;
    int socketFd = -1;
    std::optional<int> sendBufferBytes;
    std::optional<int> receiveBufferBytes;
};

struct ServerAddress {
    std::string interfaceName;
    std::string address;
};

struct ServerSnapshot {
    bool running = false;
    ServerConfig config;
    std::uint64_t runId = 0;
    std::chrono::steady_clock::time_point startedAt;
    std::chrono::steady_clock::time_point observedAt;
    std::uint64_t receivedMessages = 0;
    // Logical broadcasts with at least one successful complete recipient write.
    std::uint64_t broadcastMessages = 0;
    std::uint64_t deliveries = 0;
    std::uint64_t failedWrites = 0;
    std::uint64_t bytesReceived = 0;
    std::uint64_t bytesSent = 0;
    std::vector<ServerClientInfo> clients;
    std::vector<ServerAddress> lanAddresses;
    std::string addressDiscoveryError;
    int listenFd = -1;
    int reuseAddress = 0;
    int listenBacklog = 0;
    std::size_t maxLineBytes = 65536;
};

struct ServerEvent {
    enum class Kind { Started, Stopped, Connected, Disconnected, Received, Broadcast, Error };
    Kind kind;
    std::chrono::system_clock::time_point time;
    std::uint64_t clientId;
    std::string text;
};

// Start/stop are serialized by the owner. Snapshots and disconnectClient are
// thread-safe. Install onEvent before start and keep it fixed until stop joins
// every thread. Event callbacks run outside server locks and must queue UI work.
class SocketServer {
public:
    // Distractor for the socketServer class will call stop
    ~SocketServer();
    bool start(int port); // Original entry point, binding all IPv4 interfaces.
    bool start(const ServerConfig& config);
    void broadcast(const std::string& line, std::uint64_t sourceClient = 0);
    void stop();
    bool disconnectClient(std::uint64_t id);
    ServerSnapshot snapshot() const;
    std::string lastError() const;
    std::function<void(const ServerEvent&)> onEvent;

private:
    struct Client {
        ServerClientInfo info;
        int fd = -1;
        bool finished = false;
        std::thread thread;
    };
    void acceptLoop(int listenFd);
    void handleClient(Client* client);
    void reapFinishedClients();
    bool sendAll(int fd, const char* data, std::size_t length, std::size_t& sent, std::string& error);
    //
    void publish(ServerEvent::Kind kind, std::uint64_t client, const std::string& text) const;
    bool failStart(const std::string& error);

    mutable std::mutex stateMutex_;
    std::mutex broadcastMutex_;
    std::atomic<bool> running_{false};
    int serverFd_ = -1;
    std::thread acceptThread_;
    std::map<std::uint64_t, std::unique_ptr<Client>> clients_;
    std::uint64_t nextClientId_ = 1;
    ServerSnapshot state_;
    std::string lastError_;
};
