// File:    src/ui/MockBackend.h
// Owner:   UI Dev
// Purpose: Header-only fake IChatBackend that echoes messages back locally.
// Why:     Lets the UI developer build, run, and test the Qt6 chat window from
//          day one without waiting for SocketBackend or ShmBackend to be ready.

#pragma once
#include "IChatBackend.h"
#include <ctime>
#include <string>

// Simulates an active chat session in memory by echoing sent messages back to the UI.
class MockBackend : public IChatBackend {
public:
    // Validates that username is non-empty, marks the mock session connected,
    // and immediately emits initial user list, system greeting, and telemetry.
    bool connectSession(const ConnectionConfig& config) override {
        if (config.username.empty()) {
            lastError_ = "Username cannot be empty";
            return false;
        }
        username_ = config.username;
        connected_ = true;
        messageCount_ = 0;
        lastError_.clear();

        if (onUsersUpdated) {
            onUsersUpdated({username_});
        }
        if (onMessageReceived) {
            onMessageReceived({"System", "Connected to MockBackend as " + username_, nowHHMMSS(), true});
        }
        if (onTelemetryUpdated) {
            onTelemetryUpdated("Mock: 0 msgs");
        }
        return true;
    }

    // Echoes `text` back to the UI via onMessageReceived and updates telemetry count.
    void sendMessage(const std::string& text) override {
        if (!connected_ || text.empty()) {
            return;
        }
        ++messageCount_;
        if (onMessageReceived) {
            onMessageReceived({username_, text, nowHHMMSS(), false});
        }
        if (onTelemetryUpdated) {
            onTelemetryUpdated("Mock: " + std::to_string(messageCount_) + " msg(s)");
        }
    }

    // Ends the mock session and clears online users/telemetry in the UI.
    void disconnectSession() override {
        if (!connected_) {
            return;
        }
        connected_ = false;
        if (onMessageReceived) {
            onMessageReceived({"System", "Disconnected", nowHHMMSS(), true});
        }
        if (onUsersUpdated) {
            onUsersUpdated({});
        }
        if (onTelemetryUpdated) {
            onTelemetryUpdated("Idle");
        }
    }

    // Returns why connectSession() failed (e.g. empty username).
    std::string lastError() const override {
        return lastError_;
    }

private:
    // Returns the local wall-clock time as "HH:MM:SS" using thread-safe localtime_r.
    static std::string nowHHMMSS() {
        const std::time_t now = std::time(nullptr);
        std::tm localTm{};
        localtime_r(&now, &localTm);
        char buf[16] = {};
        if (std::strftime(buf, sizeof(buf), "%H:%M:%S", &localTm) == 0) {
            return "00:00:00";
        }
        return std::string(buf);
    }

    bool connected_ = false;
    std::string username_;
    std::string lastError_;
    int messageCount_ = 0;
};
