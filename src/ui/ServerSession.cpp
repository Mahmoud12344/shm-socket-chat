#include "ServerSession.h"
#include <QTimer>
#include <exception>

ServerSession::ServerSession(QObject* parent) : QObject(parent), timer_(new QTimer(this)) {
    timer_->setInterval(1000);
    connect(timer_, &QTimer::timeout, this, &ServerSession::refresh);
    server_.onEvent = [this](const ServerEvent& event) { emit activity(event); };
}

void ServerSession::refresh() { emit snapshotReady(server_.snapshot()); }

void ServerSession::startServer(const ServerConfig& config) {
    QString error;
    try {
        if (!server_.start(config)) error = QString::fromStdString(server_.lastError());
    } catch (const std::exception& e) {
        server_.stop();
        error = QString::fromUtf8(e.what());
    }
    timer_->start();
    refresh();
    emit commandFinished(error);
}

void ServerSession::stopServer() {
    timer_->stop();
    server_.stop();
    refresh();
    emit commandFinished({});
}

void ServerSession::disconnectClient(quint64 id) {
    const bool found = server_.disconnectClient(id);
    refresh();
    emit commandFinished(found ? QString() : tr("This client has already disconnected."));
}

void ServerSession::shutdown() {
    timer_->stop();
    server_.stop();
    emit finished();
}
