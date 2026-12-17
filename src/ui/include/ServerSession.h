#pragma once
#include "SocketServer.h"
#include <QObject>

class QTimer;
Q_DECLARE_METATYPE(ServerConfig)
Q_DECLARE_METATYPE(ServerSnapshot)
Q_DECLARE_METATYPE(ServerEvent)

// Owns the server on a Qt worker thread. Socket callbacks only emit copied data;
// snapshot polling and lifecycle commands are serialized on this worker.
class ServerSession : public QObject {
    Q_OBJECT
public:
    explicit ServerSession(QObject* parent = nullptr);
    void startServer(const ServerConfig& config);
    void stopServer();
    void disconnectClient(quint64 id);
    void shutdown();
signals:
    void snapshotReady(const ServerSnapshot& snapshot);
    void activity(const ServerEvent& event);
    void commandFinished(const QString& error);
    void finished();
private:
    void refresh();
    SocketServer server_;
    QTimer* timer_;
};
