#pragma once
#include "IChatBackend.h"
#include "SocketClient.h"
#include "SocketServer.h"
#include <mutex>
#include <string>

// Owns a TCP client and, in host mode, its server. Implements the common contract
// directly; reader callbacks and send operations share only the metrics mutex.
class SocketBackend : public IChatBackend {
public:
    ~SocketBackend() override;
    bool connectSession(const ConnectionConfig& config) override;
    void sendMessage(const std::string& text) override;
    bool trySendMessage(const std::string& text, std::string& error) override;
    void disconnectSession() override;
    std::string lastError() const override { return lastError_; }
    bool isConnected() const override { return client_.isConnected(); }

private:
    void handleLine(const std::string& line);
    SocketServer server_;
    SocketClient client_;
    bool hosting_ = false;
    std::string username_;
    std::string lastError_;
    std::mutex statsMutex_;
    Telemetry stats_;
};
