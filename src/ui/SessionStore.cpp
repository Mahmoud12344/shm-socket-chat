#include "SessionStore.h"
#include "Validation.h"
#include <QCryptographicHash>

QString backendName(oschat::BackendKind backend) {
    switch (backend) {
        case oschat::BackendKind::SharedMemory: return QStringLiteral("Shared Memory");
        case oschat::BackendKind::Sockets: return QStringLiteral("TCP sockets");
        case oschat::BackendKind::Mock: return QStringLiteral("Mock");
    }
    return {};
}

QString statusName(RoomStatus status) {
    switch (status) {
        case RoomStatus::Disconnected: return QStringLiteral("Disconnected");
        case RoomStatus::Connecting: return QStringLiteral("Connecting…");
        case RoomStatus::Connected: return QStringLiteral("Connected");
        case RoomStatus::Disconnecting: return QStringLiteral("Disconnecting…");
        case RoomStatus::Failed: return QStringLiteral("Connection failed");
        case RoomStatus::Closing: return QStringLiteral("Closing…");
    }
    return {};
}

QString canonicalRoomName(const QString& name) {
    return name.normalized(QString::NormalizationForm_C).toCaseFolded()
        .simplified().normalized(QString::NormalizationForm_C);
}

void generateRoomResources(const QString& name, ConnectionConfig& config) {
    const auto digest = QCryptographicHash::hash(canonicalRoomName(name).toUtf8(),
                                                QCryptographicHash::Sha256).toHex();
    const std::string prefix = "/oschat_v1_" + digest.toStdString();
    config.shmKey = prefix + "_shm";
    config.semName = prefix + "_sem";
    config.createIfMissing = true;
}

QString connectionIdentity(const RoomSpec& spec) {
    if (spec.backend == oschat::BackendKind::Mock) return {};
    if (spec.backend == oschat::BackendKind::SharedMemory)
        return "shm\n" + QString::fromStdString(spec.config.shmKey) + '\n'
            + QString::fromStdString(spec.config.semName);
    QString address = QString::fromStdString(spec.config.ip).trimmed().toLower();
    if (spec.config.isHost || address == "localhost") address = "127.0.0.1";
    return QString("tcp\n%1\n%2\n%3").arg(spec.config.isHost).arg(address).arg(spec.config.port);
}

QString validateProfileName(const QString& name) {
    for (auto c : name)
        if (c.category() == QChar::Other_Control || c == QChar::LineSeparator || c == QChar::ParagraphSeparator)
            return QStringLiteral("Display names cannot contain control characters.");
    const auto bytes = name.trimmed().toUtf8();
    const auto error = oschat::validation::validateUsername(bytes.toStdString());
    if (!error.empty()) return QString::fromStdString(error);
    if (bytes.size() > 31) return QStringLiteral("Use a display name of at most 31 UTF-8 bytes.");
    return {};
}

RoomState& SessionStore::addRoom(RoomSpec spec) {
    RoomState state;
    state.id = nextId_++;
    state.spec = std::move(spec);
    const auto id = state.id;
    return rooms.emplace(id, std::move(state)).first->second;
}

void SessionStore::removeRoom(quint64 id) { rooms.erase(id); }

void SessionStore::appendMessage(quint64 id, const ChatMessage& message) {
    auto& history = rooms.at(id).history;
    history.push_back(message);
    if (history.size() > 1000) history.pop_front();
}

void SessionStore::clearHistory(quint64 id) { rooms.at(id).history.clear(); }

quint64 SessionStore::findConnection(const RoomSpec& spec) const {
    const auto identity = connectionIdentity(spec);
    if (identity.isEmpty()) return 0;
    for (const auto& [id, room] : rooms)
        if (connectionIdentity(room.spec) == identity) return id;
    return 0;
}
