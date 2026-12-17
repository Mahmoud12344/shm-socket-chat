#include "ServerWindow.h"
#include "ServerSession.h"
#include <algorithm>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QScrollBar>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
QString duration(std::chrono::steady_clock::duration elapsed) {
    const auto seconds = std::max<std::int64_t>(0, std::chrono::duration_cast<std::chrono::seconds>(elapsed).count());
    return QString("%1:%2:%3").arg(seconds / 3600, 2, 10, QLatin1Char('0'))
        .arg(seconds / 60 % 60, 2, 10, QLatin1Char('0')).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}
QString eventName(ServerEvent::Kind kind) {
    switch (kind) {
        case ServerEvent::Kind::Started: return "START";
        case ServerEvent::Kind::Stopped: return "STOP";
        case ServerEvent::Kind::Connected: return "CONNECT";
        case ServerEvent::Kind::Disconnected: return "DISCONNECT";
        case ServerEvent::Kind::Received: return "RECV";
        case ServerEvent::Kind::Broadcast: return "BROADCAST";
        case ServerEvent::Kind::Error: return "ERROR";
    }
    return {};
}
}

ServerWindow::ServerWindow(const ServerConfig& config, QWidget* parent) : QMainWindow(parent) {
    qRegisterMetaType<ServerSnapshot>();
    qRegisterMetaType<ServerEvent>();
    setObjectName("serverWindow");
    setFont(QFontDatabase::systemFont(QFontDatabase::GeneralFont));
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("OS Chat — TCP Server"));
    resize(1000, 800);
    auto* central = new QWidget;
    auto* root = new QVBoxLayout(central);
    root->setSpacing(10);
    setCentralWidget(central);
    auto* header = new QHBoxLayout;
    auto* heading = new QVBoxLayout;
    title_ = new QLabel;
    title_->setObjectName("serverTitle");
    title_->setTextFormat(Qt::PlainText);
    title_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    title_->setMinimumWidth(0);
    status_ = new QLabel(tr("Starting server…"));
    status_->setObjectName("serverStatus");
    heading->addWidget(title_);
    heading->addWidget(status_);
    header->addLayout(heading, 1);
    auto* settingsButton = new QToolButton;
    settingsButton->setText(tr("Settings"));
    settingsButton->setCheckable(true);
    start_ = new QPushButton(tr("Start server"));
    start_->setObjectName("startServerButton");
    stop_ = new QPushButton(tr("Stop server"));
    stop_->setObjectName("stopServerButton");
    header->addWidget(settingsButton);
    header->addWidget(start_);
    header->addWidget(stop_);
    root->addLayout(header);

    settings_ = new QGroupBox(tr("Server configuration"));
    auto* form = new QFormLayout(settings_);
    name_ = new QLineEdit(QString::fromStdString(config.displayName));
    name_->setObjectName("serverNameEdit");
    name_->setPlaceholderText(tr("Optional display name"));
    port_ = new QSpinBox;
    port_->setObjectName("listenPortSpin");
    port_->setRange(1, 65535);
    port_->setValue(config.port);
    bind_ = new QComboBox;
    bind_->setObjectName("bindInterfaceCombo");
    bind_->addItem(tr("All interfaces — local and LAN"), "0.0.0.0");
    bind_->addItem(tr("Localhost — this computer only"), "127.0.0.1");
    bind_->setCurrentIndex(config.bindAddress == "127.0.0.1" ? 1 : 0);
    form->addRow(tr("Display name"), name_);
    form->addRow(tr("Listening port"), port_);
    form->addRow(tr("Bind interface"), bind_);
    root->addWidget(settings_);
    settings_->hide();
    connect(settingsButton, &QToolButton::toggled, settings_, &QWidget::setVisible);
    notice_ = new QLabel;
    notice_->setObjectName("serverNotice");
    notice_->setTextFormat(Qt::PlainText);
    notice_->setWordWrap(true);
    notice_->hide();
    root->addWidget(notice_);

    auto* counters = new QHBoxLayout;
    clientsCount_ = new QLabel(tr("Clients  0"));
    clientsCount_->setObjectName("serverClientCount");
    received_ = new QLabel(tr("Received  0"));
    received_->setObjectName("serverReceivedCount");
    received_->setToolTip(tr("Complete valid newline-terminated messages received across clients."));
    broadcasts_ = new QLabel(tr("Broadcasts  0"));
    broadcasts_->setObjectName("serverBroadcastCount");
    broadcasts_->setToolTip(tr("Logical broadcasts with at least one complete successful socket write."));
    uptime_ = new QLabel(tr("Uptime  00:00:00"));
    uptime_->setObjectName("serverUptime");
    for (auto* label : {clientsCount_, received_, broadcasts_, uptime_}) counters->addWidget(label, 1);
    root->addLayout(counters);

    const auto mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    auto* connection = new QGroupBox(tr("Connection information"));
    auto* connectionLayout = new QVBoxLayout(connection);
    auto* listeningRow = new QHBoxLayout;
    listeningRow->addWidget(new QLabel(tr("Listening on")));
    listening_ = new QLineEdit;
    listening_->setObjectName("listeningAddress");
    listening_->setReadOnly(true);
    listening_->setFont(mono);
    listeningRow->addWidget(listening_, 1);
    auto* copy = new QPushButton(tr("Copy selected address"));
    copy->setObjectName("copyServerAddressButton");
    listeningRow->addWidget(copy);
    localClient_ = new QPushButton(tr("Open local client"));
    localClient_->setObjectName("openLocalClientButton");
    listeningRow->addWidget(localClient_);
    connectionLayout->addLayout(listeningRow);
    addresses_ = new QListWidget;
    addresses_->setObjectName("serverAddresses");
    addresses_->setFont(mono);
    addresses_->setMaximumHeight(88);
    connectionLayout->addWidget(addresses_);
    access_ = new QLabel;
    access_->setWordWrap(true);
    connectionLayout->addWidget(access_);
    root->addWidget(connection);

    auto* splitter = new QSplitter(Qt::Vertical);
    auto* clientsPanel = new QWidget;
    auto* clientsLayout = new QVBoxLayout(clientsPanel);
    clientsLayout->setContentsMargins(0, 0, 0, 0);
    auto* clientsHeader = new QHBoxLayout;
    clientsHeader->addWidget(new QLabel(tr("Connected clients")), 1);
    disconnect_ = new QPushButton(tr("Disconnect selected client"));
    disconnect_->setObjectName("disconnectClientButton");
    clientsHeader->addWidget(disconnect_);
    clientsLayout->addLayout(clientsHeader);
    clients_ = new QTableWidget(0, 5);
    clients_->setObjectName("serverClientsTable");
    clients_->setHorizontalHeaderLabels({tr("Client"), tr("Reported username"), tr("Remote IP"), tr("Remote port"), tr("Connected for")});
    clients_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    clients_->verticalHeader()->hide();
    clients_->setSelectionBehavior(QAbstractItemView::SelectRows);
    clients_->setSelectionMode(QAbstractItemView::SingleSelection);
    clients_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    clients_->setAlternatingRowColors(true);
    clientsLayout->addWidget(clients_, 1);
    splitter->addWidget(clientsPanel);
    auto* activityPanel = new QWidget;
    auto* activityLayout = new QVBoxLayout(activityPanel);
    activityLayout->setContentsMargins(0, 0, 0, 0);
    activityLayout->addWidget(new QLabel(tr("Server activity")));
    log_ = new QPlainTextEdit;
    log_->setObjectName("serverActivityLog");
    log_->setReadOnly(true);
    log_->setFont(mono);
    log_->setMaximumBlockCount(5000);
    activityLayout->addWidget(log_, 1);
    splitter->addWidget(activityPanel);
    splitter->setSizes({200, 220});
    root->addWidget(splitter, 1);
    auto* advanced = new QToolButton;
    advanced->setText(tr("Advanced socket diagnostics"));
    advanced->setCheckable(true);
    advanced->setArrowType(Qt::RightArrow);
    advanced->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    root->addWidget(advanced, 0, Qt::AlignLeft);
    diagnostics_ = new QPlainTextEdit;
    diagnostics_->setObjectName("serverDiagnostics");
    diagnostics_->setReadOnly(true);
    diagnostics_->setFont(mono);
    diagnostics_->setMaximumHeight(155);
    diagnostics_->hide();
    root->addWidget(diagnostics_);
    connect(advanced, &QToolButton::toggled, this, [this, advanced](bool visible) {
        diagnostics_->setVisible(visible);
        advanced->setArrowType(visible ? Qt::DownArrow : Qt::RightArrow);
    });
    connect(copy, &QPushButton::clicked, this, &ServerWindow::copyAddress);
    connect(start_, &QPushButton::clicked, this, &ServerWindow::startServer);
    connect(localClient_, &QPushButton::clicked, this, [this] {
        if (snapshot_.running) emit openLocalClient(snapshot_.config.port, QString::fromStdString(snapshot_.config.displayName));
    });
    connect(clients_, &QTableWidget::itemSelectionChanged, this, &ServerWindow::updateControls);

    worker_ = new ServerSession;
    worker_->moveToThread(&thread_);
    connect(&thread_, &QThread::finished, worker_, &QObject::deleteLater);
    connect(worker_, &ServerSession::finished, &thread_, &QThread::quit, Qt::DirectConnection);
    connect(&thread_, &QThread::finished, this, [this] { if (closing_) close(); });
    connect(worker_, &ServerSession::snapshotReady, this, &ServerWindow::displaySnapshot, Qt::QueuedConnection);
    connect(worker_, &ServerSession::activity, this, &ServerWindow::appendEvent, Qt::QueuedConnection);
    connect(worker_, &ServerSession::commandFinished, this, [this](const QString& error) {
        notice_->setText(error);
        notice_->setVisible(!error.isEmpty());
        if (!error.isEmpty()) settings_->show();
        setBusy(false);
    }, Qt::QueuedConnection);
    connect(stop_, &QPushButton::clicked, this, [this] {
        status_->setText(tr("Stopping server…"));
        setBusy(true);
        QMetaObject::invokeMethod(worker_, &ServerSession::stopServer, Qt::QueuedConnection);
    });
    connect(disconnect_, &QPushButton::clicked, this, [this] {
        if (clients_->currentRow() < 0) return;
        const auto id = clients_->item(clients_->currentRow(), 0)->data(Qt::UserRole).toULongLong();
        setBusy(true);
        QMetaObject::invokeMethod(worker_, [this, id] { worker_->disconnectClient(id); });
    });
    title_->setText(config.displayName.empty() ? tr("TCP Server") : QString::fromStdString(config.displayName));
    thread_.start();
    startServer();
}

ServerWindow::~ServerWindow() {
    disconnect(&thread_, nullptr, this, nullptr);
    if (thread_.isRunning()) {
        if (!closing_) QMetaObject::invokeMethod(worker_, &ServerSession::shutdown, Qt::QueuedConnection);
        thread_.wait();
    }
}

void ServerWindow::setBusy(bool busy) { busy_ = busy; updateControls(); }

void ServerWindow::updateControls() {
    start_->setEnabled(!busy_ && !closing_ && !snapshot_.running);
    stop_->setEnabled(!busy_ && !closing_ && snapshot_.running);
    localClient_->setEnabled(!busy_ && !closing_ && snapshot_.running);
    bool disconnectable = false;
    if (clients_->currentRow() >= 0 && clients_->item(clients_->currentRow(), 0)) {
        const auto selected = clients_->item(clients_->currentRow(), 0)->data(Qt::UserRole).toULongLong();
        for (const auto& client : snapshot_.clients)
            if (client.id == selected) disconnectable = !client.disconnectRequested;
    }
    disconnect_->setEnabled(!busy_ && !closing_ && snapshot_.running && disconnectable);
    settings_->setEnabled(!busy_ && !snapshot_.running && !closing_);
}

void ServerWindow::startServer() {
    ServerConfig config;
    config.displayName = name_->text().trimmed().toStdString();
    config.bindAddress = bind_->currentData().toString().toStdString();
    config.port = port_->value();
    notice_->hide();
    status_->setText(tr("Starting server…"));
    setBusy(true);
    QMetaObject::invokeMethod(worker_, [this, config] { worker_->startServer(config); });
}

void ServerWindow::displaySnapshot(const ServerSnapshot& snapshot) {
    snapshot_ = snapshot;
    const auto displayName = snapshot.running ? QString::fromStdString(snapshot.config.displayName) : name_->text().trimmed();
    title_->setText(displayName.isEmpty() ? tr("TCP Server") : displayName);
    setWindowTitle(displayName.isEmpty() ? tr("OS Chat — TCP Server") : tr("%1 — TCP Server — OS Chat").arg(displayName));
    status_->setText(closing_ ? tr("Stopping server…") : (snapshot.running ? tr("Running · TCP / IPv4") : tr("Stopped")));
    statusBar()->showMessage(snapshot.running ? tr("%1 active connections").arg(snapshot.clients.size()) : tr("Server stopped"));
    clientsCount_->setText(tr("Clients  %1").arg(snapshot.clients.size()));
    received_->setText(tr("Received  %1").arg(snapshot.receivedMessages));
    broadcasts_->setText(tr("Broadcasts  %1").arg(snapshot.broadcastMessages));
    uptime_->setText(tr("Uptime  %1").arg(snapshot.runId ? duration(snapshot.observedAt - snapshot.startedAt) : "00:00:00"));
    listening_->setText(snapshot.running ? QString("%1:%2").arg(QString::fromStdString(snapshot.config.bindAddress)).arg(snapshot.config.port) : tr("Stopped"));
    QStringList addresses;
    if (snapshot.running) {
        addresses << QString("127.0.0.1:%1  ·  localhost").arg(snapshot.config.port);
        for (const auto& address : snapshot.lanAddresses)
            addresses << QString("%1:%2  ·  %3").arg(QString::fromStdString(address.address)).arg(snapshot.config.port).arg(QString::fromStdString(address.interfaceName));
    }
    QStringList current;
    for (int i = 0; i < addresses_->count(); ++i) current << addresses_->item(i)->text();
    if (current != addresses) {
        addresses_->clear();
        addresses_->addItems(addresses);
        if (addresses_->count()) addresses_->setCurrentRow(0);
    }
    access_->setText(snapshot.config.bindAddress == "127.0.0.1"
        ? tr("Localhost accepts connections from this computer only. LAN connections are disabled by this binding.")
        : tr("All interfaces accepts local and LAN connections. Listed interface addresses depend on your network routing and firewall."));
    if (!snapshot.addressDiscoveryError.empty()) access_->setText(tr("Address discovery failed: %1").arg(QString::fromStdString(snapshot.addressDiscoveryError)));

    quint64 selected = 0;
    if (clients_->currentRow() >= 0) selected = clients_->item(clients_->currentRow(), 0)->data(Qt::UserRole).toULongLong();
    const QSignalBlocker blockSelection(clients_);
    const int scrollPosition = clients_->verticalScrollBar()->value();
    clients_->clearSelection();
    clients_->setCurrentCell(-1, -1);
    clients_->setRowCount(static_cast<int>(snapshot.clients.size()));
    QString diagnostic = tr("Transport: TCP / IPv4\nRun: %1\nListening fd: %2\nSO_REUSEADDR: %3\nRequested listen backlog: %4\nFrame limit: %5 bytes\nrecv() bytes: %6\nsend() bytes: %7\nComplete recipient writes: %8\nFailed recipient writes: %9")
        .arg(snapshot.runId).arg(snapshot.listenFd).arg(snapshot.reuseAddress).arg(snapshot.listenBacklog).arg(snapshot.maxLineBytes)
        .arg(snapshot.bytesReceived).arg(snapshot.bytesSent).arg(snapshot.deliveries).arg(snapshot.failedWrites);
    int row = 0;
    for (const auto& client : snapshot.clients) {
        QStringList fields{QString::number(client.id), client.reportedUsername ? QString::fromStdString(*client.reportedUsername) : tr("—"),
            QString::fromStdString(client.address), QString::number(client.port), duration(snapshot.observedAt - client.connectedAt)};
        for (int column = 0; column < fields.size(); ++column) {
            auto* item = new QTableWidgetItem(fields[column]);
            item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(client.id));
            if (column == 2 || column == 3) item->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            if (column == 1) item->setToolTip(tr("Last username prefix observed in a message. The protocol does not verify identities."));
            clients_->setItem(row, column, item);
        }
        if (client.id == selected) clients_->selectRow(row);
        diagnostic += tr("\n\nClient #%1 · fd %2\nSO_SNDBUF: %3 bytes\nSO_RCVBUF: %4 bytes\nDisconnect requested: %5")
            .arg(client.id).arg(client.socketFd)
            .arg(client.sendBufferBytes ? QString::number(*client.sendBufferBytes) : tr("unavailable"))
            .arg(client.receiveBufferBytes ? QString::number(*client.receiveBufferBytes) : tr("unavailable"))
            .arg(client.disconnectRequested);
        ++row;
    }
    clients_->verticalScrollBar()->setValue(scrollPosition);
    if (diagnostics_->toPlainText() != diagnostic) diagnostics_->setPlainText(diagnostic);
    updateControls();
}

void ServerWindow::appendEvent(const ServerEvent& event) {
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(event.time.time_since_epoch()).count();
    QString text = QString::fromStdString(event.text);
    text.replace('\n', "\\n").replace('\r', "\\r").replace('\t', "\\t");
    const auto client = event.clientId ? tr(" · client #%1").arg(event.clientId) : QString();
    log_->appendPlainText(QString("%1  %2%3  %4").arg(QDateTime::fromMSecsSinceEpoch(millis).toString("HH:mm:ss.zzz"), eventName(event.kind), client, text));
}

void ServerWindow::copyAddress() {
    auto* item = addresses_->currentItem();
    if (item) QApplication::clipboard()->setText(item->text().section("  ·  ", 0, 0));
}

void ServerWindow::closeEvent(QCloseEvent* event) {
    if (!thread_.isRunning()) { event->accept(); return; }
    event->ignore();
    if (closing_) return;
    closing_ = true;
    status_->setText(tr("Stopping server…"));
    updateControls();
    QMetaObject::invokeMethod(worker_, &ServerSession::shutdown, Qt::QueuedConnection);
}
