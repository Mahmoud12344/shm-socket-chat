#pragma once

#include "SessionStore.h"
#include <QMainWindow>
#include <QPointer>
#include <vector>
#include <map>
#include <memory>

class QLabel;
class QListWidgetItem;
class QThread;
class ServerWindow;
class RoomPage;
class RoomSession;
class QCloseEvent;
namespace Ui { class MainWindow; }

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    struct Runtime {
        RoomPage* page;
        RoomSession* worker;
        QThread* thread;
        QListWidgetItem* item;
    };
    void addRoom();
    void openSetup(const RoomSpec* preset = nullptr, bool localClient = false);
    void hostServer(const RoomSpec& spec);
    void openLocalClient(int port, const QString& serverName);
    void createRoom(RoomSpec spec);
    void openRoom(quint64 id);
    void disconnectRoom(quint64 id);
    void handleConnectionLost(quint64 id, quint64 generation, const QString& reason);
    void closeRoom(quint64 id);
    void editRoom(quint64 id);
    void showDetails(quint64 id);
    void editProfile();
    void selectRoom(quint64 id);
    void refreshRoom(quint64 id);
    void refreshStatus();
    bool accepts(quint64 id, quint64 generation) const;
    bool profileEditable() const;
    quint64 activeRoom() const;

    std::unique_ptr<Ui::MainWindow> ui_;
    SessionStore store_;
    std::map<quint64, Runtime> runtimes_;
    QLabel* status_;
    QLabel* telemetry_;
    bool quitting_ = false;
#ifdef HAS_SOCKET_BACKEND
    std::vector<QPointer<ServerWindow>> servers_;
#endif
};
