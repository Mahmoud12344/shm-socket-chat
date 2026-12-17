// Validation.h - pure C++ input validation for the connection settings.
// Every function returns an empty string when the input is valid, otherwise a
// user-facing error message. No Qt dependency, so it is unit-tested separately.
#pragma once

#include <arpa/inet.h>

#include <cstdint>
#include <string>

namespace oschat::validation {

inline std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    const auto b = s.find_first_not_of(ws);
    if (b == std::string::npos) return {};
    const auto e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

inline std::string validateUsername(const std::string& raw) {
    const std::string name = trim(raw);
    if (name.empty()) return "Please enter a username before connecting.";
    std::size_t chars = 0;
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7F) return "The username contains invalid characters.";
        if ((c & 0xC0) != 0x80) ++chars;  // count UTF-8 code points
    }
    if (chars > 32) return "The username is too long (maximum 32 characters).";
    return {};
}

inline std::string validateIpAddress(const std::string& raw, bool hostMode) {
    const std::string ip = trim(raw);
    if (ip.empty()) {
        return hostMode ? "Please enter the address to listen on (for example 0.0.0.0)."
                        : "Please enter the server IP address (for example 127.0.0.1).";
    }
    if (ip == "localhost") return {};
    in_addr addr{};
    if (inet_pton(AF_INET, ip.c_str(), &addr) != 1) {
        return "'" + ip + "' is not a valid IPv4 address. Use four numbers from 0 to 255, "
               "such as 192.168.1.10.";
    }
    return {};
}

inline std::string validatePort(const std::string& raw, std::uint16_t* out = nullptr) {
    const std::string p = trim(raw);
    if (p.empty()) return "Please enter a port number.";
    const std::string msg = "The port must be a whole number between 1 and 65535.";
    if (p.size() > 5) return msg;
    unsigned value = 0;
    for (char c : p) {
        if (c < '0' || c > '9') return msg;
        value = value * 10 + static_cast<unsigned>(c - '0');
    }
    if (value < 1 || value > 65535) return msg;
    if (out) *out = static_cast<std::uint16_t>(value);
    return {};
}

// POSIX shared memory / named semaphore names: "/name", no further slashes.
inline std::string validatePosixName(const std::string& raw, const std::string& what) {
    const std::string n = trim(raw);
    if (n.empty()) return what + " must not be empty.";
    if (n.front() != '/') return what + " must start with '/' (for example /os_chat_shm).";
    if (n.size() == 1) return what + " needs at least one character after the '/'.";
    if (n.size() > 200) return what + " is too long (maximum 200 characters).";
    for (std::size_t i = 1; i < n.size(); ++i) {
        const char c = n[i];
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
        if (!ok) {
            return what + " may only contain letters, digits, '_', '-' and '.' after the leading '/'.";
        }
    }
    return {};
}

inline std::string validateBufferSizeKiB(long long kib) {
    if (kib < 4 || kib > 16384) return "The buffer size must be between 4 and 16384 KiB.";
    return {};
}

}  // namespace oschat::validation
