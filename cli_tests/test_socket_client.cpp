#include "SocketBackend.h"
#include <arpa/inet.h>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <iostream>
#include <mutex>
#include <poll.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

using namespace std::chrono_literals;
namespace {
void require(bool condition, const std::string& reason) {
    if (!condition) throw std::runtime_error(reason);
}

struct Descriptor {
    int fd;
    explicit Descriptor(int value) : fd(value) {}
    ~Descriptor() { if (fd >= 0) ::close(fd); }
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
};

class Listener {
public:
    explicit Listener(int backlog = 16, bool smallWindow = false)
        : socket_(::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0)) {
        require(socket_.fd >= 0, "Cannot create listener");
        if (smallWindow) {
            int bytes = 1024;
            require(setsockopt(socket_.fd, SOL_SOCKET, SO_RCVBUF, &bytes, sizeof(bytes)) == 0, "Cannot set receive buffer");
        }
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        require(bind(socket_.fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0, "Cannot bind listener");
        socklen_t size = sizeof(address);
        require(getsockname(socket_.fd, reinterpret_cast<sockaddr*>(&address), &size) == 0, "Cannot inspect listener");
        port = ntohs(address.sin_port);
        require(listen(socket_.fd, backlog) == 0, "Cannot listen");
    }
    int acceptPeer() {
        pollfd ready{socket_.fd, POLLIN, 0};
        require(poll(&ready, 1, 2000) > 0, "Timed out accepting peer");
        const int fd = accept(socket_.fd, nullptr, nullptr);
        require(fd >= 0, "accept failed");
        return fd;
    }
    int port;
private:
    Descriptor socket_;
};

void writeBytes(int fd, const std::string& bytes) {
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto count = send(fd, bytes.data() + offset, bytes.size() - offset, MSG_NOSIGNAL);
        require(count > 0, "Fixture send failed");
        offset += static_cast<std::size_t>(count);
    }
}

std::string receiveFrame(int fd) {
    std::string result;
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (result.find('\n') == std::string::npos) {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        require(remaining > 0, "Frame receive deadline expired");
        pollfd ready{fd, POLLIN, 0};
        require(poll(&ready, 1, static_cast<int>(remaining)) > 0, "Frame receive timed out");
        char buffer[4096];
        const auto count = recv(fd, buffer, sizeof(buffer), 0);
        require(count > 0, "Peer closed before a full frame");
        result.append(buffer, static_cast<std::size_t>(count));
    }
    return result;
}

struct Events {
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<std::string> lines;
    std::vector<std::string> losses;
    std::vector<ChatMessage> messages;
    Telemetry stats;
    int rosters = 0;

    template<class Predicate> void wait(Predicate predicate) {
        std::unique_lock lock(mutex);
        require(changed.wait_for(lock, 2500ms, [&] { return predicate(*this); }), "Callback deadline expired");
    }
    void watch(SocketClient& client) {
        client.onLineReceived = [this](const std::string& line) {
            std::lock_guard lock(mutex);
            lines.push_back(line);
            changed.notify_all();
        };
        client.onDisconnected = [this](const std::string& error) {
            std::lock_guard lock(mutex);
            losses.push_back(error);
            changed.notify_all();
        };
    }
    void watch(SocketBackend& backend) {
        backend.onMessageReceived = [this](const ChatMessage& message) {
            std::lock_guard lock(mutex);
            messages.push_back(message);
            changed.notify_all();
        };
        backend.onStatsUpdated = [this](const Telemetry& value) {
            std::lock_guard lock(mutex);
            stats = value;
            changed.notify_all();
        };
        backend.onConnectionLost = [this](const std::string& reason) {
            std::lock_guard lock(mutex);
            losses.push_back(reason);
            changed.notify_all();
        };
        backend.onUsersUpdated = [this](const auto&) {
            std::lock_guard lock(mutex);
            ++rosters;
        };
    }
};

void framingAndLifecycle() {
    Listener listener;
    Events events;
    SocketClient client;
    events.watch(client);
    require(!client.connectTo("invalid", listener.port), "Invalid address accepted");
    require(!client.connectTo("127.0.0.1", 0), "Invalid port accepted");
    require(client.connectTo("localhost", listener.port), client.lastError());
    Descriptor peer(listener.acceptPeer());
    pollfd quiet{peer.fd, POLLIN, 0};
    require(poll(&quiet, 1, 80) == 0, "Unexpected handshake bytes");
    require(!client.connectTo("localhost", listener.port) && client.isConnected(), "Second connect disrupted active connection");

    writeBytes(peer.fd, "Alice: Hel");
    writeBytes(peer.fd, "lo\r\nBob: \xf0\x9f");
    writeBytes(peer.fd, "\x98\x80\none\ntwo\n");
    events.wait([](const Events& e) { return e.lines.size() == 4; });
    require(events.lines == std::vector<std::string>({"Alice: Hello", "Bob: \xf0\x9f\x98\x80", "one", "two"}), "Stream framing failed");
    std::string error;
    require(!client.trySendLine("bad\nframe", error) && client.isConnected(), "Invalid send ended healthy connection");
    const std::string maximum(64 * 1024, 'x');
    require(client.trySendLine(maximum, error), error);
    require(receiveFrame(peer.fd) == maximum + '\n', "Incomplete send");
    require(!client.trySendLine(maximum + 'x', error), "Oversized outgoing frame accepted");
    writeBytes(peer.fd, maximum + 'x');
    events.wait([](const Events& e) { return e.losses.size() == 1; });
    require(!client.isConnected(), "Malformed stream stayed connected");
    client.disconnect();

    // Reuse the same object and cleanly unblock its reader on every iteration.
    for (int i = 0; i < 8; ++i) {
        require(client.connectTo("localhost", listener.port), client.lastError());
        Descriptor next(listener.acceptPeer());
        require(client.trySendLine("ping", error), error);
        require(receiveFrame(next.fd) == "ping\n", "Reconnect send failed");
        client.disconnect();
        client.disconnect();
    }
    require(events.losses.size() == 1, "Explicit disconnect reported a loss");

    require(client.connectTo("localhost", listener.port), client.lastError());
    {
        Descriptor next(listener.acceptPeer());
        // An incomplete final record is discarded at EOF.
        writeBytes(next.fd, "incomplete");
    }
    events.wait([](const Events& e) { return e.losses.size() == 2; });
    require(events.lines.size() == 4, "Incomplete EOF frame delivered");
    client.disconnect();

    require(client.connectTo("localhost", listener.port), client.lastError());
    {
        Descriptor next(listener.acceptPeer());
        linger reset{1, 0};
        setsockopt(next.fd, SOL_SOCKET, SO_LINGER, &reset, sizeof(reset));
    }
    events.wait([](const Events& e) { return e.losses.size() == 3; });
    client.disconnect();
    require(client.connectTo("localhost", listener.port), client.lastError());
    Descriptor last(listener.acceptPeer());
    writeBytes(last.fd, std::string("bad\0line\n", 9));
    events.wait([](const Events& e) { return e.losses.size() == 4; });
}

void deadlines() {
    // Linux's accept queue permits backlog+1 completed handshakes. Fill it so
    // the next SYN remains pending without depending on an external network.
    Listener blocked(1);
    SocketClient first, second, waiting;
    require(first.connectTo("localhost", blocked.port), first.lastError());
    require(second.connectTo("localhost", blocked.port), second.lastError());
    auto start = std::chrono::steady_clock::now();
    require(!waiting.connectTo("localhost", blocked.port), "Full accept queue did not time out");
    const auto connectTime = std::chrono::steady_clock::now() - start;
    require(connectTime >= 2500ms && connectTime < 5s && waiting.lastError().find("timed out") != std::string::npos,
            "Connect deadline failed");

    Listener stalled(16, true);
    SocketClient sender;
    require(sender.connectTo("localhost", stalled.port), sender.lastError());
    Descriptor peer(stalled.acceptPeer());
    const std::string payload(64 * 1024, 'x');
    std::string error;
    bool sent = true;
    start = std::chrono::steady_clock::now();
    for (int i = 0; i < 512 && sent; ++i) sent = sender.trySendLine(payload, error);
    require(!sent && !sender.isConnected(), "Stalled peer did not end the stream");
    require(std::chrono::steady_clock::now() - start < 6s, "Send deadline failed");
}

void backendExchange() {
    int port;
    { Listener reserve; port = reserve.port; }
    Events hostEvents, peerEvents;
    SocketBackend host, peer;
    hostEvents.watch(host);
    peerEvents.watch(peer);
    ConnectionConfig config;
    config.username = "Alice";
    config.isHost = true;
    config.port = port;
    require(host.connectSession(config), host.lastError());
    std::string error;
    require(host.trySendMessage("host-ready", error), error);
    hostEvents.wait([](const Events& e) { return e.messages.size() == 1; });
    config.username = "Bob";
    config.isHost = false;
    config.ip = "localhost";
    require(peer.connectSession(config), peer.lastError());
    require(peer.trySendMessage("peer-ready", error), error);
    peerEvents.wait([](const Events& e) { return e.messages.size() == 1; });
    hostEvents.wait([](const Events& e) { return e.messages.size() == 2; });
    require(host.trySendMessage("hello: Bob", error), error);
    require(peer.trySendMessage("reply", error), error);
    hostEvents.wait([](const Events& e) { return e.messages.size() == 4 && e.stats.messagesReceived == 2 && e.stats.messagesSent == 2; });
    peerEvents.wait([](const Events& e) { return e.messages.size() == 3 && e.stats.messagesReceived == 1 && e.stats.messagesSent == 2; });
    {
        std::lock_guard lock(peerEvents.mutex);
        require(peerEvents.messages[0].ownWrite, "Own echo lost authorship");
        bool found = false;
        for (const auto& message : peerEvents.messages)
            if (message.text == "hello: Bob") found = message.sender == "Alice" && !message.ownWrite;
        require(found, "Sender/body parsing failed");
        require(peerEvents.rosters == 0 && !peerEvents.stats.latencyMs, "Invented server metrics");
    }
    require(!peer.trySendMessage(std::string(1001, 'x'), error) && peer.isConnected(), "Message limit failed");
    require(!peer.trySendMessage("a\nb", error), "Multiline body accepted");
    require(!peer.trySendMessage(std::string("a\0b", 3), error), "NUL body accepted");
    SocketBackend invalid;
    config.username = "bad: name";
    require(!invalid.connectSession(config), "Ambiguous username accepted");
    config.username = "  ";
    require(!invalid.connectSession(config), "Blank username accepted");
    SocketBackend occupied;
    config.username = "Other";
    config.isHost = true;
    require(!occupied.connectSession(config), "Occupied host port accepted");
    host.disconnectSession();
    peerEvents.wait([](const Events& e) { return e.losses.size() == 1; });
    require(!peer.isConnected(), "Idle server loss stayed connected");
    peer.disconnectSession();
    config.isHost = false;
    require(!peer.connectSession(config), "Closed server accepted a client");
}
}

int main() {
    try {
        framingAndLifecycle();
        deadlines();
        backendExchange();
        std::cout << "Socket client/backend regression passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
