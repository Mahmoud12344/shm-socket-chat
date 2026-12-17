// Deterministic SHM contract regression: pause one reader until the ring wraps.
#include "ShmBackend.h"
#include <memory>
#include <chrono>
#include <condition_variable>
#include <future>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <unistd.h>

using namespace std::chrono_literals;

namespace {
void require(bool ok, const std::string& reason) {
    if (!ok) throw std::runtime_error(reason);
}

void run() {
    ConnectionConfig config;
    config.username = "Alex";
    config.shmKey = "/oschat_test_contract_" + std::to_string(getpid());
    config.semName = config.shmKey + "_sem";

    std::promise<void> entered;
    std::promise<void> release;
    auto gate = release.get_future();
    std::mutex mutex;
    std::condition_variable cv;
    std::vector<ChatMessage> records;
    std::promise<void> callbackStarted, finishCallback;
    auto finish = finishCallback.get_future();
    bool first = true;
    ShmBackend reader, peer;
    reader.onMessageReceived = [&](const ChatMessage& m) {
        if (first) {
            first = false;
            entered.set_value();
            // Bound the wait even if setup or a later assertion throws.
            gate.wait_for(5s);
        }
        if (!m.isSystem) {
            std::lock_guard lock(mutex);
            records.push_back(m);
            cv.notify_one();
        }
    };

    std::string error;
    ShmBackend observer;
    RoomInfo info;
    require(!observer.inspectRoom(config, info, error), "Inspection created a missing room");
    require(reader.connectSession(config), error);
    require(entered.get_future().wait_for(3s) == std::future_status::ready, "Reader did not start");
    config.createIfMissing = false;
    require(peer.connectSession(config), error);

    require(observer.inspectRoom(config, info, error), error);
    require(info.participants.size() == 2 && info.maxUsers == kShmMaxUsers
            && info.maxMessages == kShmMaxMessages && info.maxMessageBytes == kShmMaxText - 1,
            "Incorrect room inspection");
    require(!observer.isConnected(), "Inspection registered an observer");
    auto exclusive = config;
    exclusive.createIfMissing = true;
    exclusive.createExclusively = true;
    ShmBackend duplicate;
    require(!duplicate.connectSession(exclusive) && duplicate.lastError().find("already exists") != std::string::npos,
            "Exclusive create joined an existing room");
    require(observer.inspectRoom(config, info, error) && info.participants.size() == 2,
            "Inspection or failed create changed participants");

    // Use the underlying CLI entry point for one publication per sequence.
    // The first reader callback is paused while the writer wraps the ring.
    ::ShmBackend writer;
    ::ConnectionConfig native;
    native.username = "Alex";
    native.shmKey = config.shmKey;
    native.semName = config.semName;
    native.createIfMissing = false;
    require(writer.connectSession(native), writer.lastError());
    for (int i = 0; i < kShmMaxMessages + 1; ++i)
        writer.sendMessage(std::to_string(i));
    release.set_value();

    {
        std::unique_lock lock(mutex);
        require(cv.wait_for(lock, 3s, [&] { return records.size() >= kShmMaxMessages; }),
                "Timed out waiting for retained records");
        require(records.size() == kShmMaxMessages, "Wrong ring capacity");
        for (int i = 0; i < kShmMaxMessages; ++i)
            require(records[i].text == std::to_string(i + 1) && !records[i].ownWrite,
                    "Incorrect retained sequence or remote authorship");
    }

    require(reader.trySendMessage("own", error), error);
    {
        std::unique_lock lock(mutex);
        require(cv.wait_for(lock, 3s, [&] { return records.back().text == "own"; }),
                "Missing own echo");
        require(records.back().ownWrite, "Missing own-write flag");
    }
    require(!reader.trySendMessage(std::string("a\0b", 3), error), "Embedded NUL was accepted");

    // Callbacks may be replaced only after disconnect joins the reader.
    reader.disconnectSession();
    reader.onMessageReceived = [&](const ChatMessage&) {
        callbackStarted.set_value();
        finish.wait_for(5s);
    };
    require(reader.connectSession(config), reader.lastError());
    require(callbackStarted.get_future().wait_for(3s) == std::future_status::ready, "No delivery");
    auto disconnect = std::async(std::launch::async, [&] { reader.disconnectSession(); });
    require(disconnect.wait_for(80ms) == std::future_status::timeout,
            "Disconnect returned before callback finished");
    finishCallback.set_value();
    disconnect.get();
    reader.onMessageReceived = nullptr;

    std::vector<std::unique_ptr<::ShmBackend>> participants;
    for (int i = 2; i < kShmMaxUsers; ++i) {
        auto next = std::make_unique<::ShmBackend>();
        require(next->connectSession(native), next->lastError());
        participants.push_back(std::move(next));
    }
    require(observer.inspectRoom(config, info, error) && info.participants.size() == kShmMaxUsers,
            "Full-room preview lost participants");
    ::ShmBackend extra;
    require(!extra.connectSession(native) && extra.lastError().find("full") != std::string::npos,
            "Full room should reject another participant");
    auto fresh = exclusive;
    fresh.shmKey += "_exclusive";
    fresh.semName += "_exclusive";
    ShmBackend creator, joiner;
    require(creator.connectSession(fresh), creator.lastError());
    require(!duplicate.connectSession(fresh), "Two creators claimed the same room");
    fresh.createIfMissing = false;
    fresh.createExclusively = false;
    require(joiner.connectSession(fresh), joiner.lastError());
    require(observer.inspectRoom(fresh, info, error) && info.participants.size() == 2,
            "Created room cannot be inspected and joined");
    joiner.disconnectSession();
    creator.disconnectSession();
    require(!observer.inspectRoom(fresh, info, error), "Preview recreated a closed room");
    require(!joiner.connectSession(fresh), "Join recreated a room that closed after preview");

}
}

int main() {
    try {
        run();
        std::cout << "SHM contract regression passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
