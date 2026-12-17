#include "ConnectionWizard.h"
#include "MainWindow.h"
#include "RoomPage.h"
#include "RoomSession.h"
#include "Theme.h"
#include "ChatView.h"
#include "MockBackend.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QThread>
#include <QToolButton>
#include <atomic>
#include <functional>
#include <iostream>
#include <mutex>
#include <stdexcept>

namespace {
void require(bool condition, const char* error) {
    if (!condition) throw std::runtime_error(error);
}

void waitFor(const std::function<bool()>& condition) {
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < 4000) {
        QApplication::processEvents();
        QThread::msleep(2);
    }
    require(condition(), "Timed out waiting for UI state");
}

// Exercise worker scheduling and failures without kernel IPC. Real SHM exchange
// is covered separately with two GUI processes and the existing CLI.
class TestBackend : public IChatBackend {
public:
    static std::atomic<int> live;
    static std::atomic<int> publications;
    static std::mutex configMutex;
    static ConnectionConfig lastConfig;
    static std::function<void(const std::string&)> lastLossCallback;
    bool inspectRoom(const ConnectionConfig& config, RoomInfo& info, std::string& error) override {
        if (config.shmKey == "/preview_slow") QThread::msleep(100);
        if (config.shmKey == "/absent") { error = "Room unavailable"; return false; }
        info.participants = {"Alice", "Bob"};
        if (config.shmKey == "/full") info.participants.assign(16, "Guest");
        info.maxUsers = 16;
        info.maxMessages = 32;
        info.maxMessageBytes = 255;
        return true;
    }
    bool connectSession(const ConnectionConfig& config) override {
        {
            std::lock_guard lock(configMutex);
            lastConfig = config;
            lastLossCallback = onConnectionLost;
        }
        if (config.shmKey == "/slow") QThread::msleep(350);
        if (config.shmKey == "/failure") { error_ = "Test connection failure"; return false; }
        connected_ = true;
        ++live;
        if (onUsersUpdated) onUsersUpdated({config.username, "Bob"});
        if (onStatsUpdated) onStatsUpdated({0, 0, 2, std::nullopt, "Test"});
        return true;
    }
    ~TestBackend() override { disconnectSession(); }
    void disconnectSession() override {
        if (connected_) { connected_ = false; --live; }
    }
    bool isConnected() const override { return connected_; }
    std::string lastError() const override { return error_; }
    void sendMessage(const std::string& text) override { trySendMessage(text, error_); }
    bool trySendMessage(const std::string& text, std::string& error) override {
        if (text == "fail") { error = "Test send failure"; return false; }
        if (onMessageReceived) {
            onMessageReceived({"Tester", text, "", false, true});
            onMessageReceived({"Bob", "reply", "", false, false});
        }
        ++publications;
        return true;
    }
private:
    bool connected_ = false;
    std::string error_;
};
std::atomic<int> TestBackend::live{0};
std::atomic<int> TestBackend::publications{0};
std::mutex TestBackend::configMutex;
ConnectionConfig TestBackend::lastConfig;
std::function<void(const std::string&)> TestBackend::lastLossCallback;

template<class T> T* child(QObject* parent, const char* name) {
    auto* value = parent->findChild<T*>(name);
    require(value, "Missing UI control");
    return value;
}

void click(QObject* parent, const char* name) { child<QPushButton>(parent, name)->click(); }

ConnectionWizard* wizard(MainWindow& window, bool first, const QString& name,
                         oschat::BackendKind kind = oschat::BackendKind::SharedMemory) {
    waitFor([&] { return window.findChild<ConnectionWizard*>(); });
    auto* setup = window.findChild<ConnectionWizard*>();
    Q_UNUSED(first);
    auto* backend = child<QComboBox>(setup, "backendCombo");
    backend->setCurrentIndex(backend->findData(static_cast<int>(kind)));
    setup->next();
    if (setup->currentId() == 2) {
        child<QRadioButton>(setup, "createRoomRadio")->setChecked(true);
        setup->next();
    }
    if (setup->currentId() == 0) {
        child<QLineEdit>(setup, "profileNameEdit")->setText("Tester");
        setup->next();
    }
    child<QLineEdit>(setup, "roomNameEdit")->setText(name);
    return setup;
}

void finish(ConnectionWizard* setup) {
    setup->button(QWizard::FinishButton)->click();
    waitFor([&] { return !setup->isVisible(); });
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

RoomPage* active(MainWindow& window) {
    return qobject_cast<RoomPage*>(child<QStackedWidget>(&window, "roomStack")->currentWidget());
}

void connected(MainWindow& window) {
    waitFor([&] { return active(window) && child<QPushButton>(active(window), "disconnectButton")->isVisible(); });
}

void run() {
    ConnectionConfig a, b;
    generateRoomResources("  Project   Team ", a);
    generateRoomResources("project team", b);
    require(a.shmKey == b.shmKey && a.semName == b.semName, "Room normalization mismatch");
    generateRoomResources(QString::fromUtf8("Caf\xc3\xa9"), a);
    generateRoomResources(QString::fromUtf8("Cafe\xcc\x81"), b);
    require(a.shmKey == b.shmKey, "Unicode normalization mismatch");
    require(!validateProfileName(QString(32, 'a')).isEmpty(), "Oversized profile accepted");
    require(!validateProfileName("a\nb").isEmpty(), "Control character accepted");
    SessionStore store;
    RoomSpec spec;
    spec.config = a;
    auto& state = store.addRoom(spec);
    for (int i = 0; i < 1005; ++i) store.appendMessage(state.id, {"A", std::to_string(i), "", false, false});
    require(state.history.size() == 1000 && state.history.front().text == "5", "History limit failed");
    require(store.findConnection(spec) == state.id, "Duplicate lookup failed");

    // Socket implementation is absent initially; its option remains visible and disabled.
    UserProfile profile;
    ConnectionWizard unavailable(profile);
    auto* combo = child<QComboBox>(&unavailable, "backendCombo");
    auto* model = qobject_cast<QStandardItemModel*>(combo->model());
    require(!model->item(combo->findData(static_cast<int>(oschat::BackendKind::Sockets)))->isEnabled(),
            "Unavailable socket backend was enabled");

    // Join uses an asynchronous preview and cannot finish until inspection succeeds.
    ConnectionWizard joinPreview({1, "Tester"});
    joinPreview.setFont(QFont("Monospace", 12));
    joinPreview.show();
    joinPreview.next();
    require(joinPreview.currentId() == 2, "Missing join/create step");
    joinPreview.next();
    child<QLineEdit>(&joinPreview, "roomNameEdit")->setText("Existing room");
    joinPreview.next();
    require(joinPreview.currentId() == 4, "Join did not show preview");
    waitFor([&] { return joinPreview.button(QWizard::FinishButton)->isEnabled(); });
    require(child<QListWidget>(&joinPreview, "previewParticipants")->count() == 2, "Missing preview participants");
    // Wrapped preview text must never squeeze inputs or overlap adjacent rows.
    auto* memoryField = child<QLineEdit>(&joinPreview, "previewMemory");
    auto* semaphoreField = child<QLineEdit>(&joinPreview, "previewSemaphore");
    auto* previewScroll = child<QScrollArea>(&joinPreview, "previewScroll");
    for (int points : {12, 16}) {
        joinPreview.setFont(QFont("Monospace", points));
        joinPreview.resize(610, 430);
        waitFor([&] {
            return memoryField->height() >= memoryField->minimumSizeHint().height()
                && semaphoreField->height() >= semaphoreField->minimumSizeHint().height()
                && memoryField->geometry().bottom() < semaphoreField->geometry().top();
        });
        const auto bottom = semaphoreField->mapTo(previewScroll->widget(), semaphoreField->rect().bottomLeft()).y();
        auto* refreshButton = child<QPushButton>(&joinPreview, "refreshPreviewButton");
        require(bottom < refreshButton->mapTo(previewScroll->widget(), QPoint()).y(), "Preview controls overlap");
    }
    require(TestBackend::live == 0, "Preview joined the room");
    require(child<QLabel>(&joinPreview, "previewSettings")->text().contains("255"), "Missing room settings");
    joinPreview.button(QWizard::FinishButton)->click();
    require(joinPreview.result() == QDialog::Accepted, "Join was not accepted");
    require(!joinPreview.roomSpec().config.createIfMissing && !joinPreview.roomSpec().config.createExclusively,
            "Join can create a missing room");

    ConnectionWizard unavailablePreview({1, "Tester"});
    unavailablePreview.show();
    unavailablePreview.next();
    unavailablePreview.next();
    child<QLineEdit>(&unavailablePreview, "roomNameEdit")->setText("Missing room");
    child<QToolButton>(&unavailablePreview, "advancedButton")->setChecked(true);
    child<QCheckBox>(&unavailablePreview, "customResourcesCheck")->setChecked(true);
    child<QLineEdit>(&unavailablePreview, "memoryNameEdit")->setText("/absent");
    child<QLineEdit>(&unavailablePreview, "semaphoreNameEdit")->setText("/absent_sem");
    unavailablePreview.next();
    waitFor([&] { return child<QPushButton>(&unavailablePreview, "refreshPreviewButton")->isEnabled(); });
    require(!unavailablePreview.button(QWizard::FinishButton)->isEnabled(), "Missing room can be joined");
    unavailablePreview.back();
    child<QLineEdit>(&unavailablePreview, "memoryNameEdit")->setText("/full");
    unavailablePreview.next();
    waitFor([&] { return child<QLabel>(&unavailablePreview, "previewStatus")->text().contains("full"); });
    require(!unavailablePreview.button(QWizard::FinishButton)->isEnabled(), "Full room can be joined");
    unavailablePreview.back();
    child<QLineEdit>(&unavailablePreview, "memoryNameEdit")->setText("/preview_slow");
    unavailablePreview.next();
    unavailablePreview.back();
    child<QLineEdit>(&unavailablePreview, "memoryNameEdit")->setText("/absent");
    unavailablePreview.next();
    waitFor([&] { return child<QLabel>(&unavailablePreview, "previewStatus")->text().contains("Room unavailable"); });
    require(!unavailablePreview.button(QWizard::FinishButton)->isEnabled(), "Old preview enabled Join for a different room");
    unavailablePreview.reject();

    MainWindow window;
    window.show();
    auto* setup = wizard(window, true, "Project Team");
    finish(setup);
    connected(window);
    auto* first = active(window);
    window.resize(800, 500);
    QApplication::processEvents();
    require(window.width() == 800, "Workspace cannot shrink to desktop width");
    window.resize(1200, 740);
    auto* rooms = child<QListWidget>(&window, "roomList");
    require(rooms->count() == 1, "Missing first room");
    require(!child<QPushButton>(&window, "profileButton")->isEnabled(), "Connected profile is editable");
    child<QLineEdit>(first, "messageEdit")->setText("draft one");
    click(&window, "addRoomButton");
    setup = wizard(window, false, " project   team ");
    finish(setup);
    require(rooms->count() == 1 && active(window) == first, "Duplicate room was opened");

    click(&window, "addRoomButton");
    setup = wizard(window, false, "Other room");
    finish(setup);
    connected(window);
    auto* second = active(window);
    require(second != first && rooms->count() == 2, "Second room missing");
    child<QLineEdit>(second, "messageEdit")->setText("second draft");
    rooms->setCurrentRow(0);
    require(child<QLineEdit>(active(window), "messageEdit")->text() == "draft one", "Draft leaked");
    child<QLineEdit>(first, "messageEdit")->setText("fail");
    click(first, "sendButton");
    waitFor([&] { return child<QPushButton>(first, "sendButton")->isEnabled(); });
    require(child<QLineEdit>(first, "messageEdit")->text() == "fail", "Failed draft lost");
    child<QLineEdit>(first, "messageEdit")->setText("hello");
    click(first, "sendButton");
    waitFor([&] { return child<QLineEdit>(first, "messageEdit")->text().isEmpty(); });
    require(child<ChatView>(first, "chatView")->messageCount() == 2, "Message echo failed");
    require(child<ChatView>(second, "chatView")->messageCount() == 0, "History leaked");
    first->findChild<QAction*>("clearRoomAction")->trigger();
    require(child<ChatView>(first, "chatView")->messageCount() == 0, "Clear failed");

    // A hidden page keeps its own history and reports unread incoming records.
    rooms->setCurrentRow(1);
    child<QLineEdit>(first, "messageEdit")->setText("background");
    click(first, "sendButton");
    waitFor([&] { return rooms->item(0)->text().contains("1 unread"); });
    require(child<QLineEdit>(second, "messageEdit")->text() == "second draft", "Background send changed active draft");
    rooms->setCurrentRow(0);
    require(!rooms->item(0)->text().contains("unread"), "Unread did not reset");
    first->findChild<QAction*>("clearRoomAction")->trigger();

    // Queue old-generation events while the GUI is deliberately idle, then
    // invalidate that generation before Qt dispatches them.
    waitFor([&] { return child<QPushButton>(first, "sendButton")->isEnabled(); });
    const int before = TestBackend::publications;
    child<QLineEdit>(first, "messageEdit")->setText("stale");
    click(first, "sendButton");
    QElapsedTimer wait;
    wait.start();
    while (TestBackend::publications == before && wait.elapsed() < 1000) QThread::msleep(2);
    require(TestBackend::publications > before, "Worker did not publish");
    click(first, "disconnectButton");
    waitFor([&] { return child<QPushButton>(first, "reconnectButton")->isEnabled(); });
    require(child<ChatView>(first, "chatView")->messageCount() == 0, "Old generation was displayed");
    click(first, "reconnectButton");
    connected(window);

    // Verify TCP setup reaches the actual worker's IChatBackend config.
    oschat::BackendRegistry::instance().registerFactory(oschat::BackendKind::Sockets,
        [] { return std::make_unique<TestBackend>(); });
    for (int role : {0}) {
        click(&window, "addRoomButton");
        setup = wizard(window, false, "TCP conversation", oschat::BackendKind::Sockets);
        child<QRadioButton>(setup, role ? "createRoomRadio" : "joinRoomRadio")->setChecked(true);
        child<QLineEdit>(setup, "serverAddressEdit")->setText("127.0.0.2");
        child<QSpinBox>(setup, "serverPortSpin")->setValue(9123);
        finish(setup);
        connected(window);
        {
            std::lock_guard lock(TestBackend::configMutex);
            const auto& config = TestBackend::lastConfig;
            require(config.isHost == (role == 1) && config.port == 9123, "TCP role/port mapping failed");
            require(config.ip == (role ? "127.0.0.1" : "127.0.0.2"), "TCP address mapping failed");
        }
        if (role == 0) {
            auto* tcpPage = active(window);
            child<QLineEdit>(tcpPage, "messageEdit")->setText("unsent TCP draft");
            std::function<void(const std::string&)> loss;
            {
                std::lock_guard lock(TestBackend::configMutex);
                loss = TestBackend::lastLossCallback;
            }
            require(static_cast<bool>(loss), "Missing transport-loss callback");
            loss("Fixture server closed");
            waitFor([&] { return child<QPushButton>(tcpPage, "reconnectButton")->isEnabled(); });
            require(child<QLineEdit>(tcpPage, "messageEdit")->text() == "unsent TCP draft", "Idle loss discarded draft");
            require(!child<QPushButton>(tcpPage, "sendButton")->isEnabled(), "Idle loss left sending enabled");
            require(child<QLabel>(tcpPage, "rosterNotice")->isVisible(), "Unavailable roster displayed as known");
            require(child<ChatView>(tcpPage, "chatView")->messageCount() == 1, "Missing or duplicated disconnect event");
            click(tcpPage, "reconnectButton");
            connected(window);
        }
        active(window)->findChild<QAction*>("closeRoomAction")->trigger();
        waitFor([&] { return rooms->count() == 2; });
    }

    click(&window, "addRoomButton");
    setup = wizard(window, false, "Failure room");
    child<QToolButton>(setup, "advancedButton")->setChecked(true);
    child<QCheckBox>(setup, "customResourcesCheck")->setChecked(true);
    child<QLineEdit>(setup, "memoryNameEdit")->setText("/failure");
    child<QLineEdit>(setup, "semaphoreNameEdit")->setText("/failure_sem");
    finish(setup);
    waitFor([&] { return child<QPushButton>(active(window), "reconnectButton")->isEnabled(); });
    require(child<QLabel>(active(window), "roomNotice")->text() == "Test connection failure", "Missing connection error");
    active(window)->findChild<QAction*>("editRoomAction")->trigger();
    setup = wizard(window, false, "Recovered room");
    child<QCheckBox>(setup, "customResourcesCheck")->setChecked(false);
    finish(setup);
    connected(window);
    active(window)->findChild<QAction*>("closeRoomAction")->trigger();
    waitFor([&] { return rooms->count() == 2; });

    click(&window, "addRoomButton");
    setup = wizard(window, false, "Demo", oschat::BackendKind::Mock);
    finish(setup);
    connected(window);
    child<QLineEdit>(active(window), "messageEdit")->setText("mock hello");
    click(active(window), "sendButton");
    waitFor([&] { return child<QLineEdit>(active(window), "messageEdit")->text().isEmpty(); });
    require(child<ChatView>(active(window), "chatView")->messageCount() >= 2, "Mock echo failed");
    active(window)->findChild<QAction*>("closeRoomAction")->trigger();
    waitFor([&] { return rooms->count() == 2; });

    click(&window, "addRoomButton");
    setup = wizard(window, false, "Slow room");
    child<QToolButton>(setup, "advancedButton")->setChecked(true);
    child<QCheckBox>(setup, "customResourcesCheck")->setChecked(true);
    child<QLineEdit>(setup, "memoryNameEdit")->setText("/slow");
    child<QLineEdit>(setup, "semaphoreNameEdit")->setText("/slow_sem");
    finish(setup);
    require(child<QLabel>(&window, "sessionStatus")->text().contains("Connecting"), "Missing progress");
    rooms->setCurrentRow(0);
    require(active(window) == first, "Connection blocked navigation");
    // Close the pending room and then the entire app. Workers must finish safely.
    rooms->setCurrentRow(2);
    active(window)->findChild<QAction*>("closeRoomAction")->trigger();
    window.close();
    waitFor([&] { return !window.isVisible(); });
    require(TestBackend::live == 0, "Backend leaked after close");
}
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    Theme::apply(app);
    oschat::BackendRegistry::instance().registerFactory(oschat::BackendKind::SharedMemory,
        [] { return std::make_unique<TestBackend>(); });
    oschat::BackendRegistry::instance().registerFactory(oschat::BackendKind::Mock,
        [] { return std::make_unique<oschat::MockBackend>(); });
    try {
        run();
        std::cout << "Room workspace regression passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
