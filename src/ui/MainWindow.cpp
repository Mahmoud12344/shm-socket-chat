#include "MainWindow.h"
#include "ConnectionWizard.h"
#include "RoomPage.h"
#include "RoomSession.h"
#include "Theme.h"
#include "ui_MainWindow.h"
#ifdef HAS_SOCKET_BACKEND
#include "ServerWindow.h"
#endif
#ifdef HAS_SHM_BACKEND
#include "ShmLayout.h"
#endif
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), ui_(std::make_unique<Ui::MainWindow>()) {
    qRegisterMetaType<ChatMessage>();
    qRegisterMetaType<Telemetry>();
    ui_->setupUi(this);
    resize(1200, 740);
    ui_->workspaceSplitter->setSizes({200, 1000});
    ui_->workspaceSplitter->setStretchFactor(1, 1);
    ui_->workspaceSplitter->setHandleWidth(2);
    status_ = new QLabel(tr("Open a room to connect"));
    status_->setObjectName("sessionStatus");
    status_->setTextFormat(Qt::PlainText);
    status_->setMinimumWidth(0);
    status_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    telemetry_ = new QLabel;
    telemetry_->setObjectName("roomTelemetry");
    telemetry_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    statusBar()->addWidget(status_, 1);
    statusBar()->addPermanentWidget(telemetry_);
    connect(ui_->addRoomButton, &QPushButton::clicked, this, &MainWindow::addRoom);
    connect(ui_->welcomeAddButton, &QPushButton::clicked, this, &MainWindow::addRoom);
    connect(ui_->profileButton, &QPushButton::clicked, this, &MainWindow::editProfile);
    connect(ui_->roomList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item) selectRoom(item->data(Qt::UserRole).toULongLong());
    });
    QTimer::singleShot(0, this, &MainWindow::addRoom);
}

MainWindow::~MainWindow() {
#ifdef HAS_SOCKET_BACKEND
    for (auto& server : servers_) if (server) delete server.data();
#endif
    // Normal close is asynchronous. This fallback also makes destruction by an
    // embedding caller safe while a connection is still running.
    for (auto& [id, runtime] : runtimes_) {
        disconnect(runtime.thread, nullptr, this, nullptr);
        if (runtime.thread->isRunning()) {
            if (store_.rooms.at(id).status != RoomStatus::Closing)
                QMetaObject::invokeMethod(runtime.worker, &RoomSession::stop, Qt::QueuedConnection);
            runtime.thread->wait();
        }
    }
}

void MainWindow::addRoom() { openSetup(); }

void MainWindow::openSetup(const RoomSpec* preset, bool localClient) {
    if (quitting_) return;
    if (auto* existing = findChild<ConnectionWizard*>()) { existing->raise(); return; }
    auto* wizard = new ConnectionWizard(store_.profile, this, preset);
    if (localClient) wizard->prepareLocalClient();
    connect(wizard, &QDialog::accepted, this, [this, wizard] {
        if (quitting_) return;
        auto spec = wizard->roomSpec();
        if (spec.backend == oschat::BackendKind::Sockets && spec.config.isHost) {
            hostServer(spec);
            return;
        }
        store_.profile.displayName = wizard->displayName();
        ui_->profileButton->setText(QString(store_.profile.displayName).replace("&", "&&"));
        const auto duplicate = store_.findConnection(spec);
        if (duplicate) selectRoom(duplicate);
        else createRoom(std::move(spec));
    });
    connect(wizard, &QDialog::finished, wizard, &QObject::deleteLater);
    wizard->open();
}

void MainWindow::createRoom(RoomSpec spec) {
    show();
    raise();
    auto& room = store_.addRoom(std::move(spec));
    const quint64 id = room.id;
    auto* page = new RoomPage(room);
    auto* item = new QListWidgetItem(ui_->roomList);
    item->setData(Qt::UserRole, id);
    auto* thread = new QThread(this);
    auto* worker = new RoomSession(id);
    worker->moveToThread(thread);
    runtimes_.emplace(id, Runtime{page, worker, thread, item});
    ui_->roomStack->addWidget(page);

    // stop() joins the backend before quitting its event loop. Qt's standard
    // finished/deleteLater pattern releases the worker on its owning thread.
    connect(worker, &RoomSession::stopped, thread, &QThread::quit, Qt::DirectConnection);
    connect(thread, &QThread::finished, worker, &QObject::deleteLater);
    connect(thread, &QThread::finished, this, [this, id, thread] {
        auto it = runtimes_.find(id);
        if (it == runtimes_.end()) return;
        auto runtime = it->second;
        runtimes_.erase(it);
        ui_->roomStack->removeWidget(runtime.page);
        delete runtime.page;
        delete runtime.item;
        store_.removeRoom(id);
        thread->deleteLater();
        if (runtimes_.empty()) ui_->roomStack->setCurrentWidget(ui_->welcomePage);
        refreshStatus();
        if (quitting_ && runtimes_.empty()) QTimer::singleShot(0, this, &QWidget::close);
    });
    connect(worker, &RoomSession::opened, this, [this](quint64 id, quint64 generation, const QString& error) {
        if (!accepts(id, generation)) return;
        auto& room = store_.rooms.at(id);
        room.status = error.isEmpty() ? RoomStatus::Connected : RoomStatus::Failed;
        room.error = error;
        // An exclusive create applies to the initial attempt. A creator may
        // reconnect to its existing room, or recreate it after the last departure.
        if (error.isEmpty()) room.spec.config.createExclusively = false;
        if (!error.isEmpty()) {
            ++room.generation;
            room.users.clear();
            room.rosterKnown = false;
            room.metrics = {};
        }
        refreshRoom(id);
    }, Qt::QueuedConnection);
    connect(worker, &RoomSession::message, this, [this](quint64 id, quint64 generation, const ChatMessage& message) {
        if (!accepts(id, generation)) return;
        store_.appendMessage(id, message);
        auto& room = store_.rooms.at(id);
        if (activeRoom() != id && !message.isSystem && !message.ownWrite) ++room.unread;
        runtimes_.at(id).page->displayMessage(message);
        refreshRoom(id);
    }, Qt::QueuedConnection);
    connect(worker, &RoomSession::roster, this, [this](quint64 id, quint64 generation, const QStringList& users) {
        if (!accepts(id, generation)) return;
        store_.rooms.at(id).users = users;
        store_.rooms.at(id).rosterKnown = true;
        refreshRoom(id);
    }, Qt::QueuedConnection);
    connect(worker, &RoomSession::metrics, this, [this](quint64 id, quint64 generation, const Telemetry& metrics) {
        if (!accepts(id, generation)) return;
        store_.rooms.at(id).metrics = metrics;
        refreshRoom(id);
    }, Qt::QueuedConnection);
    connect(worker, &RoomSession::sent, this, [this](quint64 id, quint64 generation, const QString&, const QString& error, bool connected) {
        if (!accepts(id, generation)) return;
        auto& room = store_.rooms.at(id);
        room.sending = false;
        room.error = error;
        if (error.isEmpty()) room.draft.clear();
        if (!connected && !error.isEmpty()) {
            handleConnectionLost(id, generation, error);
        } else {
            // A successful send may race with EOF. Let the queued loss event
            // follow the reader's final messages before invalidating this session.
            refreshRoom(id);
        }
        if (activeRoom() == id) runtimes_.at(id).page->findChild<QLineEdit*>("messageEdit")->setFocus();
    }, Qt::QueuedConnection);
    connect(worker, &RoomSession::connectionLost, this, &MainWindow::handleConnectionLost, Qt::QueuedConnection);
    connect(worker, &RoomSession::disconnected, this, [this](quint64 id, quint64 generation) {
        if (!accepts(id, generation)) return;
        auto& room = store_.rooms.at(id);
        room.status = RoomStatus::Disconnected;
        room.users.clear();
        room.rosterKnown = false;
        room.metrics = {};
        refreshRoom(id);
    }, Qt::QueuedConnection);
    connect(page, &RoomPage::sendRequested, this, [this, id, worker](const QString& text) {
        auto& room = store_.rooms.at(id);
        if (room.sending || room.status != RoomStatus::Connected) return;
        room.sending = true;
        room.error.clear();
        const auto generation = room.generation;
        QMetaObject::invokeMethod(worker, [worker, generation, text] { worker->send(generation, text); });
        refreshRoom(id);
    });
    connect(page, &RoomPage::disconnectRequested, this, [this, id] { disconnectRoom(id); });
    connect(page, &RoomPage::reconnectRequested, this, [this, id] { openRoom(id); });
    connect(page, &RoomPage::closeRequested, this, [this, id] { closeRoom(id); });
    connect(page, &RoomPage::editRequested, this, [this, id] { editRoom(id); });
    connect(page, &RoomPage::detailsRequested, this, [this, id] { showDetails(id); });
    connect(page, &RoomPage::clearRequested, this, [this, id] {
        store_.clearHistory(id);
        runtimes_.at(id).page->clearConversation();
    });
    thread->start();
    selectRoom(id);
    openRoom(id);
}

bool MainWindow::accepts(quint64 id, quint64 generation) const {
    auto it = store_.rooms.find(id);
    return it != store_.rooms.end() && it->second.generation == generation
        && it->second.status != RoomStatus::Closing;
}

void MainWindow::openRoom(quint64 id) {
    auto& room = store_.rooms.at(id);
    if (room.status != RoomStatus::Disconnected && room.status != RoomStatus::Failed) return;
    room.spec.config.username = store_.profile.displayName.toStdString();
    room.status = RoomStatus::Connecting;
    room.error.clear();
    room.users.clear();
    room.rosterKnown = false;
    room.metrics = {};
    const auto generation = ++room.generation;
    const auto spec = room.spec;
    auto* worker = runtimes_.at(id).worker;
    QMetaObject::invokeMethod(worker, [worker, generation, spec] { worker->open(generation, spec); });
    refreshRoom(id);
}

void MainWindow::disconnectRoom(quint64 id) {
    auto& room = store_.rooms.at(id);
    if (room.status != RoomStatus::Connected) return;
    room.status = RoomStatus::Disconnecting;
    room.sending = false;
    room.users.clear();
    room.rosterKnown = false;
    const auto generation = ++room.generation;
    auto* worker = runtimes_.at(id).worker;
    QMetaObject::invokeMethod(worker, [worker, generation] { worker->disconnectRoom(generation); });
    refreshRoom(id);
}

void MainWindow::closeRoom(quint64 id) {
    auto& room = store_.rooms.at(id);
    if (room.status == RoomStatus::Closing) return;
    room.status = RoomStatus::Closing;
    ++room.generation;
    QMetaObject::invokeMethod(runtimes_.at(id).worker, &RoomSession::stop, Qt::QueuedConnection);
    refreshRoom(id);
}

void MainWindow::selectRoom(quint64 id) {
    auto& runtime = runtimes_.at(id);
    if (ui_->roomList->currentItem() != runtime.item) {
        ui_->roomList->setCurrentItem(runtime.item);
        return;
    }
    store_.rooms.at(id).unread = 0;
    ui_->roomStack->setCurrentWidget(runtime.page);
    refreshRoom(id);
}

quint64 MainWindow::activeRoom() const {
    auto* item = ui_->roomList->currentItem();
    return item ? item->data(Qt::UserRole).toULongLong() : 0;
}

void MainWindow::refreshRoom(quint64 id) {
    auto& room = store_.rooms.at(id);
    auto& runtime = runtimes_.at(id);
    const auto unread = room.unread ? tr(" · %1 unread").arg(room.unread) : QString();
    runtime.item->setText(room.spec.label + '\n' + statusName(room.status) + unread);
    runtime.item->setToolTip(room.spec.label + " · " + backendName(room.spec.backend));
    runtime.item->setIcon(Theme::presenceIcon(room.status == RoomStatus::Connected));
    runtime.page->refresh();
    refreshStatus();
}

void MainWindow::refreshStatus() {
    const bool editable = profileEditable();
    ui_->profileButton->setEnabled(editable && !quitting_);
    ui_->profileButton->setToolTip(editable ? tr("Edit your session display name") : tr("Disconnect all rooms before changing your display name."));
    const auto id = activeRoom();
    if (!id || !store_.rooms.count(id)) {
        status_->setText(tr("Open a room to connect"));
        telemetry_->clear();
        setWindowTitle(tr("OS Chat"));
        return;
    }
    const auto& room = store_.rooms.at(id);
    const auto& metrics = room.metrics;
    const auto latency = metrics.latencyMs ? tr("%1 ms").arg(*metrics.latencyMs, 0, 'f', 1) : tr("—");
    status_->setText(tr("%1  ·  %2  ·  Online %3")
        .arg(statusName(room.status), backendName(room.spec.backend))
        .arg(room.rosterKnown ? QString::number(room.users.size()) : tr("—")));
    telemetry_->setText(tr("Sent %1  ·  Received %2  ·  Latency %3")
        .arg(metrics.messagesSent).arg(metrics.messagesReceived).arg(latency));
    status_->setToolTip(status_->text());
    telemetry_->setToolTip(QString::fromStdString(metrics.detail));
    setWindowTitle(tr("%1 — OS Chat").arg(room.spec.label));
}

bool MainWindow::profileEditable() const {
    for (const auto& [id, room] : store_.rooms)
        if (room.status != RoomStatus::Disconnected && room.status != RoomStatus::Failed) return false;
    return true;
}

void MainWindow::editProfile() {
    if (!profileEditable()) return;
    bool ok = false;
    const auto name = QInputDialog::getText(this, tr("Session profile"), tr("Display name"),
                                           QLineEdit::Normal, store_.profile.displayName, &ok).trimmed();
    if (!ok) return;
    const auto error = validateProfileName(name);
    if (!error.isEmpty()) { statusBar()->showMessage(error, 8000); return; }
    store_.profile.displayName = name;
    ui_->profileButton->setText(QString(name).replace("&", "&&"));
    for (auto& [id, room] : store_.rooms) room.spec.config.username = name.toStdString();
}

void MainWindow::editRoom(quint64 id) {
    auto& room = store_.rooms.at(id);
    if (room.status != RoomStatus::Disconnected && room.status != RoomStatus::Failed) return;
    if (findChild<ConnectionWizard*>()) return;
    auto* wizard = new ConnectionWizard(store_.profile, this, &room.spec);
    connect(wizard, &QDialog::accepted, this, [this, id, wizard] {
        if (quitting_ || !store_.rooms.count(id)) return;
        auto spec = wizard->roomSpec();
        if (spec.backend == oschat::BackendKind::Sockets && spec.config.isHost) {
            hostServer(spec);
            return;
        }
        auto duplicate = store_.findConnection(spec);
        if (duplicate && duplicate != id) {
            selectRoom(duplicate);
            statusBar()->showMessage(tr("That connection is already open."), 5000);
            return;
        }
        auto& room = store_.rooms.at(id);
        // An endpoint change starts a separate conversation when history exists.
        // Keep the original page so editing settings cannot discard prior messages.
        if (!room.history.empty() && connectionIdentity(room.spec) != connectionIdentity(spec)) {
            createRoom(std::move(spec));
            return;
        }
        room.spec = std::move(spec);
        openRoom(id);
    });
    connect(wizard, &QDialog::finished, wizard, &QObject::deleteLater);
    wizard->open();
}

void MainWindow::showDetails(quint64 id) {
    const auto& room = store_.rooms.at(id);
    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Room details"));
    auto* root = new QVBoxLayout(dialog);
    auto* form = new QFormLayout;
    QStringList copied;
    auto row = [&](const QString& label, const QString& value) {
        auto* field = new QLineEdit(value);
        field->setReadOnly(true);
        field->setMinimumWidth(350);
        form->addRow(label, field);
        copied.append(label + " = " + value);
    };
    row(tr("Conversation"), room.spec.label);
    row(tr("Backend"), backendName(room.spec.backend));
    row(tr("State"), statusName(room.status));
    row(tr("Display name"), QString::fromStdString(room.spec.config.username));
    if (room.spec.backend == oschat::BackendKind::SharedMemory) {
        row(tr("Shared memory"), QString::fromStdString(room.spec.config.shmKey));
        row(tr("Semaphore"), QString::fromStdString(room.spec.config.semName));
        row(tr("Resource naming"), room.spec.customResources ? tr("Custom") : tr("Room name · SHA-256 · v1"));
#ifdef HAS_SHM_BACKEND
        row(tr("Capacity"), tr("%1 participants · %2 shared records").arg(kShmMaxUsers).arg(kShmMaxMessages));
#endif
    } else if (room.spec.backend == oschat::BackendKind::Sockets) {
        row(tr("Role"), room.spec.config.isHost ? tr("Host") : tr("Join"));
        row(tr("Address"), QString::fromStdString(room.spec.config.ip));
        row(tr("Port"), QString::number(room.spec.config.port));
    }
    root->addLayout(form);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* copy = buttons->addButton(tr("Copy details"), QDialogButtonBox::ActionRole);
    connect(copy, &QPushButton::clicked, dialog, [copied] { QApplication::clipboard()->setText(copied.join('\n')); });
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    root->addWidget(buttons);
    dialog->open();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (runtimes_.empty()) {
        quitting_ = false;
        ui_->addRoomButton->setEnabled(true);
        event->accept();
        return;
    }
    event->ignore();
    if (quitting_) return;
    quitting_ = true;
    ui_->addRoomButton->setEnabled(false);
    for (auto* wizard : findChildren<ConnectionWizard*>()) wizard->reject();
    for (const auto& [id, runtime] : runtimes_) closeRoom(id);
}

void MainWindow::handleConnectionLost(quint64 id, quint64 generation, const QString& reason) {
    if (!accepts(id, generation)) return;
    auto& room = store_.rooms.at(id);
    ++room.generation;
    room.status = RoomStatus::Failed;
    room.sending = false;
    room.error = reason;
    room.users.clear();
    room.rosterKnown = false;
    ChatMessage notice;
    notice.sender = "System";
    notice.text = tr("Disconnected: %1").arg(reason).toStdString();
    notice.isSystem = true;
    store_.appendMessage(id, notice);
    runtimes_.at(id).page->displayMessage(notice);
    refreshRoom(id);
}

void MainWindow::hostServer(const RoomSpec& spec) {
#ifdef HAS_SOCKET_BACKEND
    ServerConfig config;
    config.displayName = spec.label.toStdString();
    config.bindAddress = spec.config.bindAddress;
    config.port = spec.config.port;
    auto* console = new ServerWindow(config);
    servers_.push_back(console);
    connect(console, &ServerWindow::openLocalClient, this, &MainWindow::openLocalClient);
    console->show();
    if (store_.rooms.empty()) hide();
#else
    Q_UNUSED(spec);
    statusBar()->showMessage(tr("TCP server hosting is unavailable in this build."), 6000);
#endif
}

void MainWindow::openLocalClient(int port, const QString& serverName) {
    RoomSpec spec;
    spec.backend = oschat::BackendKind::Sockets;
    spec.label = serverName.isEmpty() ? tr("Local client · %1").arg(port) : tr("%1 · local client").arg(serverName);
    spec.config.ip = "127.0.0.1";
    spec.config.port = port;
    if (store_.profile.displayName.isEmpty()) {
        openSetup(&spec, true);
        return;
    }
    spec.config.username = store_.profile.displayName.toStdString();
    const auto duplicate = store_.findConnection(spec);
    show();
    if (duplicate) selectRoom(duplicate);
    else createRoom(std::move(spec));
}
