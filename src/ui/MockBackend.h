// MockBackend.h - in-process simulated chat backend (no network, no IPC).
//
// Lets the GUI run and be tested on its own. A worker thread simulates other
// users: bots reply to your messages, chat on their own, join/leave, and
// telemetry ticks once per second. All callbacks follow the IChatBackend contract.
#pragma once

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <ctime>
#include <condition_variable>
#include <mutex>
#include <random>
#include <thread>
#include <utility>

#include "IChatBackend.h"
#include "Validation.h"

namespace oschat {

class MockBackend final : public IChatBackend {
public:
    MockBackend() = default;
    MockBackend(const MockBackend&) = delete;
    MockBackend& operator=(const MockBackend&) = delete;

    ~MockBackend() override {
        disconnectSession();
    }

    std::string lastError() const override { return lastError_; }
    bool connectSession(const ConnectionConfig& config) override {
        return connectImpl(config, lastError_);
    }
    void sendMessage(const std::string& text) override { trySendMessage(text, lastError_); }

    bool connectImpl(const ConnectionConfig& config, std::string& error) {
        const std::string user = validation::trim(config.username);
        if (user.empty()) {
            error = "The username must not be empty.";
            return false;
        }
        if (isBotName(user)) {
            error = "The name '" + user + "' is used by a simulated user. Please pick another one.";
            return false;
        }
        std::vector<std::string> users;
        {
            std::lock_guard<std::mutex> lk(m_);
            if (connected_) {
                error = "Already connected. Disconnect first.";
                return false;
            }
            connected_ = true;
            stop_ = false;
            username_ = user;
            sent_ = 0;
            received_ = 0;
            daveOnline_ = false;
            pending_.clear();
            users = usersLocked();
        }
        worker_ = std::thread([this] { run(); });

        emitMessage(systemMessage("Connected to the Mock backend as " + user + "."));
        emitUsers(users);
        return true;
    }

    void disconnectSession() override {
        {
            std::lock_guard<std::mutex> lk(m_);
            if (!connected_) return;
            connected_ = false;
            stop_ = true;
        }
        cv_.notify_all();
        if (worker_.joinable()) worker_.join();  // no locks held: worker may need them
        {
            std::lock_guard<std::mutex> lk(m_);
            pending_.clear();
        }
        emitMessage(systemMessage("Disconnected from the Mock backend."));
        emitUsers({});
    }

    bool isConnected() const override {
        std::lock_guard<std::mutex> lk(m_);
        return connected_;
    }

    bool trySendMessage(const std::string& rawText, std::string& error) override {
        const std::string text = validation::trim(rawText);
        std::string user;
        {
            std::lock_guard<std::mutex> lk(m_);
            if (!connected_) {
                error = "You are not connected. Connect before sending messages.";
                return false;
            }
            if (text.empty()) {
                error = "Cannot send an empty message.";
                return false;
            }
            if (text.size() > kMaxMessageBytes) {
                error = "The message is too long (maximum 1000 bytes).";
                return false;
            }
            user = username_;
            ++sent_;
            // Usually one of the bots answers a little later.
            if (rng_() % 10 < 6) {
                const auto bots = onlineBotsLocked();
                const std::string& bot = bots[rng_() % bots.size()];
                const auto delay = std::chrono::milliseconds(600 + rng_() % 1200);
                pending_.push_back({Clock::now() + delay, bot, pickReply(text)});
            }
        }
        ChatMessage m;
        m.sender = user;
        m.ownWrite = true;
        m.text = text;
        m.isSystem = false;
        emitMessage(m);
        return true;
    }

private:
    using Clock = std::chrono::steady_clock;
    static constexpr std::size_t kMaxMessageBytes = 1000;

    struct Pending {
        Clock::time_point due;
        std::string bot;
        std::string text;
    };

    static const std::vector<std::string>& bots() {
        static const std::vector<std::string> b{"Alice", "Bob", "Carol"};
        return b;
    }

    static bool isBotName(const std::string& n) {
        auto lower = [](std::string s) {
            std::transform(s.begin(), s.end(), s.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        };
        const std::string l = lower(n);
        if (l == "dave") return true;
        return std::any_of(bots().begin(), bots().end(),
                           [&](const std::string& b) { return lower(b) == l; });
    }

    static ChatMessage systemMessage(const std::string& text) {
        ChatMessage m;
        m.text = text;
        m.isSystem = true;
        return m;
    }

    std::vector<std::string> usersLocked() const {
        std::vector<std::string> u{username_};
        for (const auto& b : bots()) u.push_back(b);
        if (daveOnline_) u.push_back("Dave");
        return u;
    }

    std::vector<std::string> onlineBotsLocked() const {
        std::vector<std::string> u = bots();
        if (daveOnline_) u.push_back("Dave");
        return u;
    }

    std::string pickReply(const std::string& userText) {
        static const std::vector<std::string> replies{
            "Got it, thanks!", "Interesting point.", "I agree with that.",
            "Can you tell me more?", "Nice one \xF0\x9F\x91\x8D", "Haha, good one.",
            "Let me think about that for a second.", "Works for me."};
        if (userText.find('?') != std::string::npos) return "Good question - I'd say yes.";
        return replies[rng_() % replies.size()];
    }

    void emitMessage(ChatMessage m) {
        const auto time = std::chrono::system_clock::to_time_t(m.observedAt);
        std::tm local{};
        localtime_r(&time, &local);
        char stamp[16];
        std::strftime(stamp, sizeof(stamp), "%H:%M:%S", &local);
        m.timestamp = stamp;
        std::lock_guard<std::mutex> lk(cbm_);
        if (onMessageReceived) onMessageReceived(m);
    }
    void emitUsers(const std::vector<std::string>& u) {
        std::lock_guard<std::mutex> lk(cbm_);
        if (onUsersUpdated) onUsersUpdated(u);
    }
    void emitTelemetry(const Telemetry& t) {
        std::lock_guard<std::mutex> lk(cbm_);
        if (onStatsUpdated) onStatsUpdated(t);
    }

    void run() {
        static const std::vector<std::string> chatter{
            "Anyone tried the new build yet?", "Coffee break in five.",
            "Remember the OS project deadline!", "Semaphores are my favourite.",
            "Did someone say threads?", "Looks like the GUI is working nicely."};
        std::mt19937 local{std::random_device{}()};
        const auto start = Clock::now();
        auto nextChatter = start + std::chrono::seconds(6 + local() % 5);
        auto nextPresence = start + std::chrono::seconds(18);
        auto nextTelemetry = start;

        std::unique_lock<std::mutex> lk(m_);
        while (!stop_) {
            cv_.wait_for(lk, std::chrono::milliseconds(200), [this] { return stop_; });
            if (stop_) break;
            const auto now = Clock::now();

            std::vector<ChatMessage> messages;
            bool usersChanged = false;
            std::vector<std::string> users;
            bool telemetryDue = false;
            Telemetry tel;

            for (auto it = pending_.begin(); it != pending_.end();) {
                if (it->due <= now) {
                    ChatMessage m;
                    m.sender = it->bot;
                    m.text = it->text;
                    messages.push_back(m);
                    it = pending_.erase(it);
                } else {
                    ++it;
                }
            }
            if (now >= nextChatter) {
                const auto online = onlineBotsLocked();
                ChatMessage m;
                m.sender = online[local() % online.size()];
                m.text = chatter[local() % chatter.size()];
                messages.push_back(m);
                nextChatter = now + std::chrono::seconds(7 + local() % 8);
            }
            if (now >= nextPresence) {
                daveOnline_ = !daveOnline_;
                messages.push_back(
                    systemMessage(std::string("Dave ") + (daveOnline_ ? "joined" : "left") +
                                  " the chat."));
                usersChanged = true;
                nextPresence = now + std::chrono::seconds(20);
            }
            for (const auto& m : messages) {
                if (!m.isSystem) ++received_;  // system notices don't count
            }
            if (usersChanged) users = usersLocked();
            if (now >= nextTelemetry) {
                telemetryDue = true;
                nextTelemetry = now + std::chrono::seconds(1);
                tel.messagesSent = sent_;
                tel.messagesReceived = received_;
                tel.onlineUsers = static_cast<int>(usersLocked().size());
                tel.latencyMs = 2.0 + static_cast<double>(local() % 1300) / 100.0;
                tel.detail = "Mock backend - simulated latency, no real network";
            }

            lk.unlock();  // never call out while holding the state lock
            for (const auto& m : messages) emitMessage(m);
            if (usersChanged) emitUsers(users);
            if (telemetryDue) emitTelemetry(tel);
            lk.lock();
        }
    }

    mutable std::mutex m_;  // guards the state below
    std::condition_variable cv_;
    std::thread worker_;
    bool connected_ = false;
    bool stop_ = false;
    bool daveOnline_ = false;
    std::string username_;
    std::uint64_t sent_ = 0;
    std::uint64_t received_ = 0;
    std::vector<Pending> pending_;
    std::mt19937 rng_{std::random_device{}()};  // used under m_

    std::mutex cbm_;  // guards callbacks; held while invoking them (see contract)
    std::string lastError_;
};

}  // namespace oschat
