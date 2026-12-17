#pragma once

#include "BackendRegistry.h"
#include <QString>
#include <QStringList>
#include <deque>
#include <map>

// Session values have no widget or backend ownership. Persistence can be added
// at SessionStore's operations when a database schema is introduced.
struct UserProfile {
    quint64 id = 1;
    QString displayName;
};

struct RoomSpec {
    oschat::BackendKind backend = oschat::BackendKind::SharedMemory;
    QString label;
    ConnectionConfig config;
    bool customResources = false;
};

enum class RoomStatus { Disconnected, Connecting, Connected, Disconnecting, Failed, Closing };

struct RoomState {
    quint64 id = 0;
    quint64 generation = 0;
    RoomSpec spec;
    RoomStatus status = RoomStatus::Disconnected;
    QString draft;
    QString error;
    QStringList users;
    bool rosterKnown = false;
    Telemetry metrics;
    std::deque<ChatMessage> history;
    int unread = 0;
    bool sending = false;
};

QString backendName(oschat::BackendKind backend);
QString statusName(RoomStatus status);
QString canonicalRoomName(const QString& name);
void generateRoomResources(const QString& name, ConnectionConfig& config);
QString connectionIdentity(const RoomSpec& spec);
QString validateProfileName(const QString& name);

class SessionStore {
public:
    UserProfile profile;
    std::map<quint64, RoomState> rooms;

    RoomState& addRoom(RoomSpec spec);
    void removeRoom(quint64 id);
    void appendMessage(quint64 id, const ChatMessage& message);
    void clearHistory(quint64 id);
    quint64 findConnection(const RoomSpec& spec) const;

private:
    quint64 nextId_ = 1;
};
