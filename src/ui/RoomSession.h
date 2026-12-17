#pragma once

#include "SessionStore.h"
#include <QObject>
#include <memory>

Q_DECLARE_METATYPE(ChatMessage)
Q_DECLARE_METATYPE(Telemetry)
Q_DECLARE_METATYPE(RoomInfo)

// Lives on a room's worker thread. Lifecycle and sends are serialized by that
// thread's event queue. Backend reader callbacks only emit value-owned signals.
class RoomSession : public QObject {
    Q_OBJECT
public:
    explicit RoomSession(quint64 roomId);
    void inspect(quint64 request, const RoomSpec& spec);
    void open(quint64 generation, const RoomSpec& spec);
    void send(quint64 generation, const QString& text);
    void disconnectRoom(quint64 generation);
    void stop();

signals:
    void inspected(quint64 request, const RoomInfo& info, const QString& error);
    void opened(quint64 id, quint64 generation, const QString& error);
    void message(quint64 id, quint64 generation, const ChatMessage& message);
    void roster(quint64 id, quint64 generation, const QStringList& users);
    void metrics(quint64 id, quint64 generation, const Telemetry& metrics);
    void sent(quint64 id, quint64 generation, const QString& text, const QString& error, bool connected);
    void connectionLost(quint64 id, quint64 generation, const QString& reason);
    void disconnected(quint64 id, quint64 generation);
    void stopped();

private:
    void releaseBackend();
    void handleConnectionLost(quint64 generation, const QString& reason);
    const quint64 id_;
    quint64 generation_ = 0;
    std::unique_ptr<IChatBackend> backend_;
};
