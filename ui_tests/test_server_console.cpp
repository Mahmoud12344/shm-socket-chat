#include "MainWindow.h"
#include "ConnectionWizard.h"
#include "ServerWindow.h"
#include "SocketBackend.h"
#include "SocketClient.h"
#include "RoomPage.h"
#include "ChatView.h"
#include "Theme.h"
#ifdef HAS_SHM_BACKEND
#include "ShmBackend.h"
#endif
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QThread>
#include <QToolButton>
#include <arpa/inet.h>
#include <atomic>
#include <iostream>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace {
void require(bool ok, const char* error) { if (!ok) throw std::runtime_error(error); }
void waitFor(const std::function<bool()>& predicate) {
    QElapsedTimer timer;
    timer.start();
    while (!predicate() && timer.elapsed() < 5000) {
        QApplication::processEvents();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QThread::msleep(2);
    }
    require(predicate(), "Console UI deadline expired");
}
template<class T> T* child(QObject* parent, const char* name) {
    auto* result = parent->findChild<T*>(name);
    require(result, "Missing server UI control");
    return result;
}
void click(QObject* parent, const char* name) { child<QPushButton>(parent, name)->click(); }
int unusedPort() {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    require(fd >= 0, "Cannot reserve test port");
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    require(bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0, "Cannot bind test port");
    socklen_t length = sizeof(address);
    getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length);
    close(fd);
    return ntohs(address.sin_port);
}
ServerWindow* console() {
    for (auto* window : QApplication::topLevelWidgets())
        if (auto* server = qobject_cast<ServerWindow*>(window)) return server;
    return nullptr;
}
void finish(ConnectionWizard* wizard) {
    wizard->button(QWizard::FinishButton)->click();
    waitFor([&] { return !wizard->isVisible(); });
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}
void run() {
    MainWindow workspace;
    workspace.show();
    waitFor([&] { return workspace.findChild<ConnectionWizard*>(); });
    auto* wizard = workspace.findChild<ConnectionWizard*>();
    require(wizard->currentId() == 1, "Application did not start at backend selection");
    auto* backend = child<QComboBox>(wizard, "backendCombo");
    backend->setCurrentIndex(backend->findData(static_cast<int>(oschat::BackendKind::Sockets)));
    wizard->next();
    child<QRadioButton>(wizard, "createRoomRadio")->setChecked(true);
    wizard->next();
    require(wizard->currentId() == 3 && wizard->displayName().isEmpty(), "Host requires a chat username");
    const int port = unusedPort();
    child<QSpinBox>(wizard, "serverPortSpin")->setValue(port);
    child<QComboBox>(wizard, "bindInterfaceCombo")->setCurrentIndex(1);
    require(child<QLineEdit>(wizard, "roomNameEdit")->text().isEmpty(), "Server name is mandatory");
    finish(wizard);
    waitFor([&] { return console() != nullptr; });
    QPointer<ServerWindow> server = console();
    auto* table = child<QTableWidget>(server, "serverClientsTable");
    waitFor([&] { return child<QPushButton>(server, "stopServerButton")->isEnabled(); });
    require(!workspace.isVisible(), "Host entered the chat workspace");
    require(!server->findChild<ChatView*>() && !server->findChild<QLineEdit*>("messageEdit") && !server->findChild<QListWidget*>("roomList"),
            "Server console contains chat controls");
    require(table->rowCount() == 0 && child<QLabel>(server, "serverClientCount")->text().endsWith('0'), "Host created an automatic chat client");
    require(child<QLineEdit>(server, "listeningAddress")->text() == QString("127.0.0.1:%1").arg(port), "Wrong listening endpoint");
    require(child<QListWidget>(server, "serverAddresses")->count() == 1, "Localhost advertises LAN addresses");
    click(server, "copyServerAddressButton");
    require(QApplication::clipboard()->text() == QString("127.0.0.1:%1").arg(port), "Copied wrong endpoint");

    std::atomic<int> echoes{0};
    SocketClient alice, bob;
    alice.onLineReceived = [&](const std::string&) { ++echoes; };
    std::string error;
    require(alice.connectTo("127.0.0.1", port), "Cannot connect Alice");
    require(bob.connectTo("127.0.0.1", port), "Cannot connect Bob");
    waitFor([&] { return table->rowCount() == 2; });
    require(table->item(0, 1)->text() == "—" && table->item(1, 1)->text() == "—", "Silent clients have invented usernames");
    require(table->item(0, 2)->text() == "127.0.0.1" && table->item(0, 3)->text().toInt() > 0, "Missing remote endpoint");
    require(alice.trySendLine("Alice: console test", error), "Cannot send Alice message");
    waitFor([&] { return table->item(0, 1)->text() == "Alice" && child<QLabel>(server, "serverBroadcastCount")->text().endsWith('1'); });
    require(child<QLabel>(server, "serverReceivedCount")->text().endsWith('1'), "Wrong receive count");
    require(child<QPlainTextEdit>(server, "serverDiagnostics")->toPlainText().contains("SO_SNDBUF"), "Missing socket diagnostics");
    const auto logs = child<QPlainTextEdit>(server, "serverActivityLog")->toPlainText();
    require(logs.contains("CONNECT") && logs.contains("RECV") && logs.contains("BROADCAST"), "Missing runtime activity logs");
    table->selectRow(0);
    click(server, "disconnectClientButton");
    waitFor([&] { return table->rowCount() == 1 && !alice.isConnected(); });
    require(bob.isConnected(), "Admin disconnected the wrong client");
    require(bob.trySendLine("Bob: still connected", error), "Surviving client cannot send");
    waitFor([&] { return child<QLabel>(server, "serverReceivedCount")->text().endsWith('2'); });
    server->resize(850, 650);
    QApplication::processEvents();
    require(server->width() <= 850, "Console cannot resize");
    server->grab().save("/tmp/oschat-server-console.png");
    click(server, "stopServerButton");
    waitFor([&] { return child<QPushButton>(server, "startServerButton")->isEnabled(); });
    require(table->rowCount() == 0 && !bob.isConnected(), "Stop did not clean clients");
    child<QLineEdit>(server, "serverNameEdit")->setText("Main server");
    child<QComboBox>(server, "bindInterfaceCombo")->setCurrentIndex(0);
    click(server, "startServerButton");
    waitFor([&] { return child<QPushButton>(server, "stopServerButton")->isEnabled(); });
    require(child<QLineEdit>(server, "listeningAddress")->text() == QString("0.0.0.0:%1").arg(port), "All-interface restart failed");

    ServerConfig conflict;
    conflict.port = port;
    QPointer<ServerWindow> failed = new ServerWindow(conflict);
    failed->show();
    waitFor([&] { return child<QLabel>(failed, "serverNotice")->isVisible(); });
    require(child<QLabel>(failed, "serverNotice")->text().contains("already in use"), "Binding error missing");
    failed->close();
    waitFor([&] { return failed.isNull(); });

    // Opening a local client asks for a chat profile only at this point.
    click(server, "openLocalClientButton");
    waitFor([&] { return workspace.findChild<ConnectionWizard*>(); });
    wizard = workspace.findChild<ConnectionWizard*>();
    require(wizard->currentId() == 0, "Local client skipped the profile prompt");
    child<QLineEdit>(wizard, "profileNameEdit")->setText("Operator");
    wizard->next();
    require(wizard->currentId() == 3, "Local client endpoint was not preselected");
    finish(wizard);
    waitFor([&] { return workspace.isVisible() && table->rowCount() == 1; });
    auto* page = child<QStackedWidget>(&workspace, "roomStack")->currentWidget();
    waitFor([&] { return child<QPushButton>(page, "sendButton")->isEnabled(); });
    child<QLineEdit>(page, "messageEdit")->setText("Separate local client");
    click(page, "sendButton");
    waitFor([&] { return table->item(0, 1)->text() == "Operator"; });
    require(child<ChatView>(page, "chatView")->messageCount() == 1, "Local echo duplicated or lost");
    child<QLineEdit>(page, "messageEdit")->setText("keep draft");
    server->close();
    waitFor([&] { return server.isNull() && child<QPushButton>(page, "reconnectButton")->isEnabled(); });
    require(child<QLineEdit>(page, "messageEdit")->text() == "keep draft", "Server close discarded client draft");
#ifdef HAS_SHM_BACKEND
    click(&workspace, "addRoomButton");
    waitFor([&] { return workspace.findChild<ConnectionWizard*>(); });
    wizard = workspace.findChild<ConnectionWizard*>();
    backend = child<QComboBox>(wizard, "backendCombo");
    backend->setCurrentIndex(backend->findData(static_cast<int>(oschat::BackendKind::SharedMemory)));
    wizard->next();
    child<QRadioButton>(wizard, "createRoomRadio")->setChecked(true);
    wizard->next();
    child<QLineEdit>(wizard, "roomNameEdit")->setText(QString("Console test %1").arg(getpid()));
    finish(wizard);
    page = child<QStackedWidget>(&workspace, "roomStack")->currentWidget();
    waitFor([&] { return child<QPushButton>(page, "sendButton")->isEnabled(); });
#endif
    workspace.close();
    waitFor([&] { return !workspace.isVisible(); });

    // Canceling a console while its start is queued must join its worker too.
    conflict.port = unusedPort();
    QPointer<ServerWindow> pending = new ServerWindow(conflict);
    pending->show();
    pending->close();
    waitFor([&] { return pending.isNull(); });
    SocketServer probe;
    require(probe.start(conflict), "Canceled start leaked the listening port");
    probe.stop();
}
}
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    Theme::apply(app);
    oschat::BackendRegistry::instance().registerFactory(oschat::BackendKind::Sockets, [] { return std::make_unique<SocketBackend>(); });
#ifdef HAS_SHM_BACKEND
    oschat::BackendRegistry::instance().registerFactory(oschat::BackendKind::SharedMemory, [] { return std::make_unique<ShmBackend>(); });
#endif
    try { run(); std::cout << "Server console regression passed\n"; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
