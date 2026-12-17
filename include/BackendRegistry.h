// Factory registry for implementations of the shared IChatBackend contract.
#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <utility>

#include "IChatBackend.h"

namespace oschat {

enum class BackendKind { Mock, Sockets, SharedMemory };

using BackendFactory = std::function<std::unique_ptr<IChatBackend>()>;

class BackendRegistry {
public:
    static BackendRegistry& instance() {
        static BackendRegistry registry;  // function-local: safe during static initialisation
        return registry;
    }

    // Registers (or replaces) the factory for a kind. Thread-safe.
    void registerFactory(BackendKind kind, BackendFactory factory) {
        std::lock_guard<std::mutex> lk(m_);
        factories_[index(kind)] = std::move(factory);
    }

    bool isAvailable(BackendKind kind) const {
        std::lock_guard<std::mutex> lk(m_);
        return static_cast<bool>(factories_[index(kind)]);
    }

    // Creates a new backend instance, or nullptr if none is registered / the factory fails.
    std::unique_ptr<IChatBackend> create(BackendKind kind) const {
        BackendFactory f;
        {
            std::lock_guard<std::mutex> lk(m_);
            f = factories_[index(kind)];
        }
        return f ? f() : nullptr;
    }

private:
    BackendRegistry() = default;
    static constexpr std::size_t index(BackendKind k) { return static_cast<std::size_t>(k); }

    mutable std::mutex m_;
    BackendFactory factories_[3];
};

// Registers a factory at static-initialisation time (put one in a backend's .cpp).
struct BackendRegistrar {
    BackendRegistrar(BackendKind kind, BackendFactory factory) {
        BackendRegistry::instance().registerFactory(kind, std::move(factory));
    }
};

}  // namespace oschat
