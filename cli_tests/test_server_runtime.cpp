#include "SocketServer.h"
#include "SocketClient.h"
#include <arpa/inet.h>
#include <condition_variable>
#include <iostream>
#include <future>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

using namespace std::chrono_literals;
namespace {
void require(bool ok, const std::string& message) { if (!ok) throw std::runtime_error(message); }
int unusedPort() {
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    require(fd >= 0, "socket fixture failed");
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    require(bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0, "bind fixture failed");
    socklen_t size = sizeof(address);
    getsockname(fd, reinterpret_cast<sockaddr*>(&address), &size);
    close(fd);
    return ntohs(address.sin_port);
}
struct Events {
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<ServerEvent> entries;
    std::vector<std::string> echoes;
    template<class Predicate> void wait(Predicate predicate) {
        std::unique_lock lock(mutex);
        require(changed.wait_for(lock, 3s, predicate), "Server event deadline expired");
    }
};
void run() {
    Events events;
    SocketServer server;
    server.onEvent = [&](const ServerEvent& event) {
        // Reentrant snapshot reads prove callbacks run outside the state lock.
        server.snapshot();
        std::lock_guard lock(events.mutex);
        events.entries.push_back(event);
        events.changed.notify_all();
    };
    ServerConfig config;
    config.displayName = "Test server";
    config.bindAddress = "127.0.0.1";
    config.port = unusedPort();
    require(server.start(config), server.lastError());
    auto initial = server.snapshot();
    require(initial.running && initial.clients.empty() && initial.receivedMessages == 0, "Dedicated host created a client");
    require(initial.lanAddresses.empty() && initial.listenFd >= 0 && initial.reuseAddress == 1, "Invalid localhost diagnostics");
    SocketServer occupied;
    require(!occupied.start(config) && occupied.lastError().find("already in use") != std::string::npos, "Occupied port accepted");
    SocketClient alice, silent;
    alice.onLineReceived = [&](const std::string& line) {
        std::lock_guard lock(events.mutex);
        events.echoes.push_back(line);
        events.changed.notify_all();
    };
    require(alice.connectTo("localhost", config.port), alice.lastError());
    require(silent.connectTo("localhost", config.port), silent.lastError());
    events.wait([&] { return server.snapshot().clients.size() == 2; });
    const auto before = server.snapshot();
    require(!before.clients[0].reportedUsername && !before.clients[1].reportedUsername, "Invented usernames");
    require(before.clients[0].address == "127.0.0.1" && before.clients[0].port > 0 && before.clients[0].sendBufferBytes > 0,
            "Missing real client endpoint/diagnostics");
    std::string error;
    require(alice.trySendLine("Alice: hello", error), error);
    events.wait([&] { return !events.echoes.empty() && server.snapshot().broadcastMessages == 1; });
    auto after = server.snapshot();
    require(after.receivedMessages == 1 && after.broadcastMessages == 1 && after.deliveries == 2,
            "Incorrect logical message/recipient counters");
    require(after.bytesReceived == 13 && after.bytesSent == 26, "Incorrect byte counters");
    require(after.clients[0].reportedUsername == std::optional<std::string>("Alice") && !after.clients[1].reportedUsername,
            "Reported username not based on observed traffic");
    const auto aliceId = after.clients[0].id;
    const auto silentId = after.clients[1].id;
    require(server.disconnectClient(aliceId), "Cannot disconnect selected client");
    events.wait([&] { return server.snapshot().clients.size() == 1; });
    require(!server.disconnectClient(aliceId), "Stale client id accepted");
    require(server.snapshot().clients.front().id == silentId && silent.isConnected(), "Wrong client disconnected");
    alice.disconnect();
    require(alice.connectTo("localhost", config.port), alice.lastError());
    events.wait([&] { return server.snapshot().clients.size() == 2; });
    after = server.snapshot();
    require(after.clients.back().id != aliceId, "Reused client identity");
    server.stop();
    const auto stopped = server.snapshot();
    require(!stopped.running && stopped.clients.empty() && stopped.listenFd == -1, "Stop leaked client/listener resources");
    require(server.snapshot().observedAt == stopped.observedAt, "Stopped uptime continues growing");
    alice.disconnect();
    silent.disconnect();
    config.bindAddress = "0.0.0.0";
    require(server.start(config), server.lastError());
    auto restarted = server.snapshot();
    require(restarted.runId > initial.runId && restarted.receivedMessages == 0 && restarted.broadcastMessages == 0,
            "Restart counters were not reset");
    // A peer that never reads must not prevent shutdown from joining handlers.
    const int blockedFd = socket(AF_INET, SOCK_STREAM, 0);
    require(blockedFd >= 0, "Cannot create stalled peer");
    int smallWindow = 1024;
    setsockopt(blockedFd, SOL_SOCKET, SO_RCVBUF, &smallWindow, sizeof(smallWindow));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(config.port);
    require(connect(blockedFd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0, "Cannot connect stalled peer");
    events.wait([&] { return server.snapshot().clients.size() == 1; });
    auto writer = std::async(std::launch::async, [&] {
        for (int i = 0; i < 256; ++i) server.broadcast(std::string(65536, 'x'));
    });
    require(writer.wait_for(80ms) == std::future_status::timeout, "Fixture did not create backpressure");
    const auto stopStart = std::chrono::steady_clock::now();
    server.stop();
    writer.get();
    close(blockedFd);
    require(std::chrono::steady_clock::now() - stopStart < 2s, "Backpressure blocked shutdown");
    server.stop();
    {
        std::lock_guard lock(events.mutex);
        bool received = false, broadcast = false, disconnected = false, stoppedEvent = false;
        for (const auto& event : events.entries) {
            received |= event.kind == ServerEvent::Kind::Received;
            broadcast |= event.kind == ServerEvent::Kind::Broadcast;
            disconnected |= event.kind == ServerEvent::Kind::Disconnected;
            stoppedEvent |= event.kind == ServerEvent::Kind::Stopped;
            require(event.time.time_since_epoch().count() > 0, "Missing event timestamp");
        }
        require(received && broadcast && disconnected && stoppedEvent, "Missing activity events");
    }
}
}
int main() {
    try { run(); std::cout << "Server runtime regression passed\n"; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
