#pragma once
#include "SocketServer.h"
#include <QMainWindow>
#include <QThread>

class ServerSession;
class QLabel;
class QLineEdit;
class QComboBox;
class QSpinBox;
class QPushButton;
class QListWidget;
class QTableWidget;
class QPlainTextEdit;
class QCloseEvent;

class ServerWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit ServerWindow(const ServerConfig& config, QWidget* parent = nullptr);
    ~ServerWindow() override;
signals:
    void openLocalClient(int port, const QString& serverName);
protected:
    void closeEvent(QCloseEvent* event) override;
private:
    void startServer();
    void setBusy(bool busy);
    void updateControls();
    void displaySnapshot(const ServerSnapshot& snapshot);
    void appendEvent(const ServerEvent& event);
    void copyAddress();

    ServerSnapshot snapshot_;
    bool busy_ = false;
    bool closing_ = false;
    QThread thread_;
    ServerSession* worker_;
    QWidget* settings_;
    QLineEdit* name_;
    QComboBox* bind_;
    QSpinBox* port_;
    QLabel* title_;
    QLabel* status_;
    QLabel* notice_;
    QLabel* clientsCount_;
    QLabel* received_;
    QLabel* broadcasts_;
    QLabel* uptime_;
    QLineEdit* listening_;
    QListWidget* addresses_;
    QLabel* access_;
    QPushButton* start_;
    QPushButton* stop_;
    QPushButton* localClient_;
    QPushButton* disconnect_;
    QTableWidget* clients_;
    QPlainTextEdit* log_;
    QPlainTextEdit* diagnostics_;
};
