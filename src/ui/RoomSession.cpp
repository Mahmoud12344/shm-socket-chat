#include "RoomSession.h"
#include <exception>

RoomSession::RoomSession(quint64 roomId) : id_(roomId) {}

void RoomSession::releaseBackend() {
    if (!backend_) return;
    // Keep callback captures alive until disconnect has joined every reader.
    backend_->disconnectSession();
    backend_.reset();
}

void RoomSession::inspect(quint64 request, const RoomSpec& spec) {
    RoomInfo info;
    std::string error;
    try {
        auto backend = oschat::BackendRegistry::instance().create(spec.backend);
        if (!backend) error = "This backend is unavailable in this build.";
        else if (!backend->inspectRoom(spec.config, info, error) && error.empty())
            error = "This room could not be inspected.";
    } catch (const std::exception& e) {
        error = e.what();
    }
    emit inspected(request, info, QString::fromStdString(error));
}

void RoomSession::open(quint64 generation, const RoomSpec& spec) {
    releaseBackend();
    generation_ = generation;
    QString error;
    try {
        if (spec.backend == oschat::BackendKind::Sockets && spec.config.isHost) {
            emit opened(id_, generation, tr("Use the dedicated Server Console to host a TCP server."));
            return;
        }
        backend_ = oschat::BackendRegistry::instance().create(spec.backend);
        if (!backend_) {
            error = tr("This backend is unavailable in this build.");
        } else {
            backend_->onConnectionLost = [this, generation](const std::string& reason) {
                // The callback can be running on a reader we must join. Defer
                // cleanup to this worker, after its current open/send finishes.
                QMetaObject::invokeMethod(this, [this, generation, reason] {
                    handleConnectionLost(generation, QString::fromStdString(reason));
                }, Qt::QueuedConnection);
            };
            backend_->onMessageReceived = [this, generation](const ChatMessage& value) {
                emit message(id_, generation, value);
            };
            backend_->onUsersUpdated = [this, generation](const std::vector<std::string>& values) {
                QStringList users;
                for (const auto& value : values) users.append(QString::fromStdString(value));
                emit roster(id_, generation, users);
            };
            backend_->onStatsUpdated = [this, generation](const Telemetry& value) {
                emit metrics(id_, generation, value);
            };
            if (!backend_->connectSession(spec.config)) {
                error = QString::fromStdString(backend_->lastError());
                if (error.isEmpty()) error = tr("The backend could not open this connection.");
            }
        }
    } catch (const std::exception& e) {
        error = QString::fromUtf8(e.what());
    }
    if (!error.isEmpty()) releaseBackend();
    emit opened(id_, generation, error);
}

void RoomSession::send(quint64 generation, const QString& text) {
    if (generation != generation_) return;
    std::string error;
    bool ok = false;
    try {
        ok = backend_ && backend_->trySendMessage(text.toStdString(), error);
    } catch (const std::exception& e) {
        error = e.what();
    }
    if (!ok && error.empty()) error = "The room is disconnected.";
    emit sent(id_, generation, text, QString::fromStdString(error), backend_ && backend_->isConnected());
}

void RoomSession::disconnectRoom(quint64 generation) {
    generation_ = generation;
    releaseBackend();
    emit disconnected(id_, generation);
}

void RoomSession::stop() {
    releaseBackend();
    emit stopped();
}

void RoomSession::handleConnectionLost(quint64 generation, const QString& reason) {
    if (generation != generation_) return;
    releaseBackend();
    emit connectionLost(id_, generation, reason);
}
