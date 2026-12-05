// File:    src/socket/SocketClient.h
// Owner:   Sockets Dev 2
// Purpose: Declares the TCP client connection and background reader class.
// Why:     Isolates client-side connect/send/recv code in its own file so Dev 2
//          can work independently from SocketServer.

#pragma once
#include <functional>
#include <string>

// Connects over TCP to a SocketServer, sends outgoing lines, and notifies a
// callback whenever a complete line arrives from the server.
class SocketClient {
public:
    // Connects to the server at `ip`:`port` and registers `username`.
    // Returns true on success, or false with a reason in lastError().
    bool connectTo(const std::string& ip, int port, const std::string& username);

    // Sends a single formatted line over the connected TCP socket.
    void sendLine(const std::string& line);

    // Closes the socket and joins the background reader thread.
    void disconnect();

    // Returns the last error message set when connectTo() fails.
    std::string lastError() const;

    // Invoked on the reader thread whenever a full '\n'-terminated line arrives.
    std::function<void(const std::string&)> onLineReceived;

private:
    std::string lastError_;
};
