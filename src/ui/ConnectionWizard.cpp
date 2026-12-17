#include "ConnectionWizard.h"
#include "Validation.h"
#include "RoomSession.h"
#include <QDateTime>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QThread>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWizardPage>

// QWizard enables Finish only after the selected room has a usable snapshot.
class RoomPreviewPage : public QWizardPage {
public:
    bool isComplete() const override { return ready_; }
    void setReady(bool ready) {
        ready_ = ready;
        emit completeChanged();
    }
private:
    bool ready_ = false;
};

ConnectionWizard::ConnectionWizard(const UserProfile& profile, QWidget* parent, const RoomSpec* existing)
    : QWizard(parent) {
    qRegisterMetaType<RoomInfo>();
    setObjectName("connectionWizard");
    setWindowTitle(existing ? tr("Connection settings") : tr("Open a room"));
    setWizardStyle(QWizard::ClassicStyle);
    setOption(QWizard::NoBackButtonOnStartPage);
    setButtonText(QWizard::FinishButton, tr("Open room"));
    resize(650, 560);

    auto* profilePage = new QWizardPage;
    profilePage->setTitle(tr("Your profile"));
    profilePage->setSubTitle(tr("Use one display name across your rooms for this app session."));
    auto* profileLayout = new QFormLayout(profilePage);
    profile_ = new QLineEdit(profile.displayName);
    profile_->setObjectName("profileNameEdit");
    profile_->setPlaceholderText(tr("Display name"));
    profileLayout->addRow(tr("Display name"), profile_);
    setPage(0, profilePage);

    auto* backendPage = new QWizardPage;
    backendPage->setTitle(tr("Connection"));
    backendPage->setSubTitle(tr("Choose how this conversation connects."));
    auto* backendLayout = new QFormLayout(backendPage);
    backend_ = new QComboBox;
    backend_->setObjectName("backendCombo");
    for (auto kind : {oschat::BackendKind::SharedMemory, oschat::BackendKind::Sockets, oschat::BackendKind::Mock}) {
        const bool available = oschat::BackendRegistry::instance().isAvailable(kind);
        QString title = backendName(kind);
        if (!available) title += tr(" — unavailable in this build");
        backend_->addItem(title, static_cast<int>(kind));
        auto* model = qobject_cast<QStandardItemModel*>(backend_->model());
        model->item(backend_->count() - 1)->setEnabled(available);
    }
    backendLayout->addRow(tr("Backend"), backend_);
    auto* backendInfo = new QLabel(tr("Shared Memory connects apps on this machine. TCP sockets supports joining a server or hosting when its backend is available."));
    backendInfo->setWordWrap(true);
    backendLayout->addRow(backendInfo);
    setPage(1, backendPage);

    auto* actionPage = new QWizardPage;
    actionPage->setTitle(tr("Join or create"));
    auto* actionLayout = new QVBoxLayout(actionPage);
    actionDescription_ = new QLabel;
    actionDescription_->setWordWrap(true);
    actionLayout->addWidget(actionDescription_);
    join_ = new QRadioButton(tr("Join room"));
    join_->setObjectName("joinRoomRadio");
    create_ = new QRadioButton(tr("Create a new room"));
    create_->setObjectName("createRoomRadio");
    join_->setChecked(true);
    actionLayout->addWidget(join_);
    actionLayout->addWidget(create_);
    actionLayout->addStretch();
    setPage(2, actionPage);

    auto* detailsPage = new QWizardPage;
    detailsPage->setTitle(tr("Room details"));
    auto* layout = new QVBoxLayout(detailsPage);
    description_ = new QLabel;
    description_->setWordWrap(true);
    layout->addWidget(description_);
    auto* form = new QFormLayout;
    roomName_ = new QLineEdit;
    roomName_->setObjectName("roomNameEdit");
    roomName_->setPlaceholderText(tr("e.g. Project team"));
    roomLabel_ = new QLabel(tr("Room name"));
    form->addRow(roomLabel_, roomName_);
    layout->addLayout(form);

    socketSettings_ = new QWidget;
    auto* socketForm = new QFormLayout(socketSettings_);
    socketForm->setContentsMargins(0, 0, 0, 0);
    address_ = new QLineEdit("127.0.0.1");
    address_->setObjectName("serverAddressEdit");
    address_->setPlaceholderText(tr("IPv4 address or localhost"));
    addressLabel_ = new QLabel(tr("Server address"));
    socketForm->addRow(addressLabel_, address_);
    port_ = new QSpinBox;
    port_->setObjectName("serverPortSpin");
    port_->setRange(1, 65535);
    port_->setValue(8080);
    socketForm->addRow(tr("Port"), port_);
    bind_ = new QComboBox;
    bind_->setObjectName("bindInterfaceCombo");
    bind_->addItem(tr("All interfaces — local and LAN"), "0.0.0.0");
    bind_->addItem(tr("Localhost — this computer only"), "127.0.0.1");
    bindLabel_ = new QLabel(tr("Bind interface"));
    socketForm->addRow(bindLabel_, bind_);
    layout->addWidget(socketSettings_);

    advanced_ = new QToolButton;
    advanced_->setObjectName("advancedButton");
    advanced_->setText(tr("Advanced"));
    advanced_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    advanced_->setArrowType(Qt::RightArrow);
    advanced_->setCheckable(true);
    layout->addWidget(advanced_, 0, Qt::AlignLeft);
    resourceSettings_ = new QWidget;
    auto* resourceForm = new QFormLayout(resourceSettings_);
    resourceForm->setContentsMargins(0, 0, 0, 0);
    custom_ = new QCheckBox(tr("Use custom resource names"));
    custom_->setObjectName("customResourcesCheck");
    resourceForm->addRow(custom_);
    memory_ = new QLineEdit;
    memory_->setObjectName("memoryNameEdit");
    semaphore_ = new QLineEdit;
    semaphore_->setObjectName("semaphoreNameEdit");
    resourceForm->addRow(tr("Shared memory"), memory_);
    resourceForm->addRow(tr("Semaphore"), semaphore_);
    layout->addWidget(resourceSettings_);
    error_ = new QLabel;
    error_->setObjectName("wizardError");
    error_->setWordWrap(true);
    error_->setTextFormat(Qt::PlainText);
    layout->addWidget(error_);
    layout->addStretch();
    setPage(3, detailsPage);

    preview_ = new RoomPreviewPage;
    preview_->setTitle(tr("Review room"));
    preview_->setSubTitle(tr("Inspect the current participants and settings, then join when you are ready."));
    // Wrapped text grows with the desktop font. Let the preview body scroll
    // instead of compressing its fields into the wizard's navigation buttons.
    auto* previewPageLayout = new QVBoxLayout(preview_);
    previewPageLayout->setContentsMargins(0, 0, 0, 0);
    auto* previewScroll = new QScrollArea;
    previewScroll->setObjectName("previewScroll");
    previewScroll->setWidgetResizable(true);
    previewScroll->setFrameShape(QFrame::NoFrame);
    previewScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* previewBody = new QWidget;
    auto* previewLayout = new QVBoxLayout(previewBody);
    previewLayout->setSizeConstraint(QLayout::SetMinimumSize);
    previewScroll->setWidget(previewBody);
    previewPageLayout->addWidget(previewScroll);
    previewStatus_ = new QLabel;
    previewStatus_->setObjectName("previewStatus");
    previewStatus_->setTextFormat(Qt::PlainText);
    previewStatus_->setWordWrap(true);
    previewLayout->addWidget(previewStatus_);
    previewSettings_ = new QLabel;
    previewSettings_->setObjectName("previewSettings");
    previewSettings_->setWordWrap(true);
    previewLayout->addWidget(previewSettings_);
    participants_ = new QListWidget;
    participants_->setObjectName("previewParticipants");
    previewLayout->addWidget(participants_, 1);
    // Give the form its own minimum-sized container. A nested form can be
    // squeezed below its fields' size hints when the wizard header wraps.
    auto* previewResources = new QWidget;
    auto* previewForm = new QFormLayout(previewResources);
    previewForm->setContentsMargins(0, 0, 0, 0);
    previewForm->setSizeConstraint(QLayout::SetMinimumSize);
    previewMemory_ = new QLineEdit;
    previewMemory_->setObjectName("previewMemory");
    previewMemory_->setReadOnly(true);
    previewSemaphore_ = new QLineEdit;
    previewSemaphore_->setObjectName("previewSemaphore");
    previewSemaphore_->setReadOnly(true);
    previewForm->addRow(tr("Shared memory"), previewMemory_);
    previewForm->addRow(tr("Semaphore"), previewSemaphore_);
    previewLayout->addWidget(previewResources);
    refresh_ = new QPushButton(tr("Refresh preview"));
    refresh_->setObjectName("refreshPreviewButton");
    previewLayout->addWidget(refresh_, 0, Qt::AlignLeft);
    auto* snapshotNotice = new QLabel(tr("The participant list is a snapshot. Availability is checked again when you join."));
    snapshotNotice->setWordWrap(true);
    previewLayout->addWidget(snapshotNotice);
    setPage(4, preview_);

    connect(advanced_, &QToolButton::toggled, this, [this](bool expanded) {
        advanced_->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
        resourceSettings_->setVisible(expanded);
    });
    connect(custom_, &QCheckBox::toggled, this, &ConnectionWizard::updateResources);
    connect(roomName_, &QLineEdit::textChanged, this, &ConnectionWizard::updateResources);
    connect(join_, &QRadioButton::toggled, this, &ConnectionWizard::updateDetails);
    connect(bind_, &QComboBox::currentIndexChanged, this, &ConnectionWizard::updateDetails);
    connect(memory_, &QLineEdit::textChanged, this, &ConnectionWizard::invalidatePreview);
    connect(semaphore_, &QLineEdit::textChanged, this, &ConnectionWizard::invalidatePreview);
    connect(refresh_, &QPushButton::clicked, this, &ConnectionWizard::inspectRoom);
    connect(backend_, &QComboBox::currentIndexChanged, this, &ConnectionWizard::updateDetails);
    connect(this, &QWizard::currentIdChanged, this, [this](int id) {
        updateDetails();
        if (id == 4) inspectRoom();
        else invalidatePreview();
    });

    int selected = -1;
    if (existing) selected = backend_->findData(static_cast<int>(existing->backend));
    else {
        for (int i = 0; i < backend_->count(); ++i) {
            auto kind = static_cast<oschat::BackendKind>(backend_->itemData(i).toInt());
            if (oschat::BackendRegistry::instance().isAvailable(kind)) { selected = i; break; }
        }
    }
    backend_->setCurrentIndex(selected);
    if (existing) {
        roomName_->setText(existing->label);
        if (existing->backend == oschat::BackendKind::Sockets)
            create_->setChecked(existing->config.isHost);
        address_->setText(QString::fromStdString(existing->config.ip));
        port_->setValue(existing->config.port);
        bind_->setCurrentIndex(existing->config.bindAddress == "127.0.0.1" ? 1 : 0);
        custom_->setChecked(existing->customResources);
        if (existing->customResources) {
            memory_->setText(QString::fromStdString(existing->config.shmKey));
            semaphore_->setText(QString::fromStdString(existing->config.semName));
            advanced_->setChecked(true);
        }
    }
    setStartId(1);
    updateDetails();
}

QString ConnectionWizard::displayName() const { return profile_->text().trimmed(); }

oschat::BackendKind ConnectionWizard::selectedBackend() const {
    return static_cast<oschat::BackendKind>(backend_->currentData().toInt());
}

void ConnectionWizard::updateDetails() {
    const auto kind = selectedBackend();
    const bool socket = kind == oschat::BackendKind::Sockets;
    const bool shared = kind == oschat::BackendKind::SharedMemory;
    socketSettings_->setVisible(socket);
    const bool host = create_->isChecked();
    bind_->setVisible(host);
    bindLabel_->setVisible(host);
    address_->setVisible(!host);
    addressLabel_->setVisible(!host);
    advanced_->setVisible(shared);
    resourceSettings_->setVisible(shared && advanced_->isChecked());
    roomLabel_->setText(socket ? (host ? tr("Server display name (optional)") : tr("Conversation label (optional)")) : tr("Room name"));
    join_->setText(socket ? tr("Join a server") : tr("Join room"));
    create_->setText(socket ? tr("Host a server") : tr("Create a new room"));
    actionDescription_->setText(socket ? tr("Connect to a running server, or start hosting a new conversation.")
        : tr("Join an existing named room after reviewing its participants, or create a new room."));
    if (shared) description_->setText(create_->isChecked()
        ? tr("Choose a name for your new room. Creation fails if that room already exists.")
        : tr("Enter the existing room name. Next shows its participants and settings before you join."));
    else if (socket) {
        if (host) description_->setText(bind_->currentData().toString() == "127.0.0.1"
            ? tr("Host a dedicated server on this computer only. Clients on other computers cannot connect through a localhost binding. Hosting requires no chat username. Open a local client separately to participate.")
            : tr("Host a dedicated server for local and LAN clients. LAN access depends on your network routing and firewall. Hosting requires no chat username."));
        else description_->setText(tr("The label identifies this conversation locally. Use distinct display names. This TCP server broadcasts messages; participant lists and room previews are unavailable."));
    }
    else description_->setText(tr("Open an independent demo conversation with simulated participants."));
    setButtonText(QWizard::FinishButton, shared ? (create_->isChecked() ? tr("Create room") : tr("Join room"))
        : (socket ? (host ? tr("Host server") : tr("Join server")) : tr("Open demo")));
    updateResources();
}

void ConnectionWizard::updateResources() {
    memory_->setReadOnly(!custom_->isChecked());
    semaphore_->setReadOnly(!custom_->isChecked());
    if (custom_->isChecked()) return;
    ConnectionConfig generated;
    generateRoomResources(roomName_->text(), generated);
    memory_->setText(QString::fromStdString(generated.shmKey));
    semaphore_->setText(QString::fromStdString(generated.semName));
    memory_->setCursorPosition(0);
    semaphore_->setCursorPosition(0);
}

bool ConnectionWizard::validateCurrentPage() {
    if (currentId() == 0) {
        const auto error = validateProfileName(displayName());
        page(0)->setSubTitle(error.isEmpty() ? tr("Use one display name across your rooms for this app session.") : error);
        return error.isEmpty();
    }
    const auto kind = selectedBackend();
    if (!oschat::BackendRegistry::instance().isAvailable(kind)) return false;
    if (currentId() == 4) return preview_->isComplete();
    if (currentId() != 3) return true;

    QString error;
    for (QChar c : roomName_->text()) {
        if (c.category() == QChar::Other_Control || c == QChar::LineSeparator || c == QChar::ParagraphSeparator)
            error = tr("Room names cannot contain control characters.");
    }
    result_ = {};
    result_.backend = kind;
    result_.label = roomName_->text().simplified();
    result_.config.username = displayName().toStdString();
    if (kind == oschat::BackendKind::Sockets) {
        result_.config.isHost = create_->isChecked();
        result_.config.ip = result_.config.isHost ? "127.0.0.1" : address_->text().trimmed().toLower().toStdString();
        result_.config.port = port_->value();
        const auto ipError = oschat::validation::validateIpAddress(result_.config.ip, result_.config.isHost);
        if (!ipError.empty()) error = QString::fromStdString(ipError);
        result_.config.bindAddress = bind_->currentData().toString().toStdString();
        if (!result_.config.isHost && result_.label.isEmpty()) result_.label = tr("%1:%2").arg(QString::fromStdString(result_.config.ip)).arg(result_.config.port);
        if (result_.config.isHost) result_.config.username.clear();
    } else {
        if (result_.label.isEmpty()) error = tr("Enter a room name.");
        if (kind == oschat::BackendKind::SharedMemory) {
            result_.customResources = custom_->isChecked();
            result_.config.createIfMissing = create_->isChecked();
            result_.config.createExclusively = create_->isChecked();
            result_.config.shmKey = memory_->text().trimmed().toStdString();
            result_.config.semName = semaphore_->text().trimmed().toStdString();
            const auto memoryError = oschat::validation::validatePosixName(result_.config.shmKey, "Shared memory name");
            const auto semError = oschat::validation::validatePosixName(result_.config.semName, "Semaphore name");
            if (!memoryError.empty()) error = QString::fromStdString(memoryError);
            else if (!semError.empty()) error = QString::fromStdString(semError);
            else if (result_.config.shmKey == result_.config.semName) error = tr("Use distinct resource names.");
        }
    }
    error_->setText(error);
    return error.isEmpty();
}

ConnectionWizard::~ConnectionWizard() {
    // Inspection waits at most 200 ms for the semaphore and never starts a reader.
    // Keep the worker and its signals alive until that outstanding read finishes.
    if (inspectionThread_) {
        inspectionThread_->quit();
        inspectionThread_->wait();
    }
}

void ConnectionWizard::prepareLocalClient() {
    // The endpoint and role were supplied by a running server console.
    setStartId(profile_->text().isEmpty() ? 0 : 3);
    restart();
}

int ConnectionWizard::nextId() const {
    if (currentId() == 0) return 3;
    if (currentId() == 1) {
        if (selectedBackend() == oschat::BackendKind::Mock) return profile_->text().isEmpty() ? 0 : 3;
        return 2;
    }
    if (currentId() == 2) {
        if (selectedBackend() == oschat::BackendKind::Sockets && create_->isChecked()) return 3;
        return profile_->text().isEmpty() ? 0 : 3;
    }
    if (currentId() == 3)
        return selectedBackend() == oschat::BackendKind::SharedMemory && join_->isChecked() ? 4 : -1;
    return -1;
}

void ConnectionWizard::invalidatePreview() {
    ++inspectionRequest_;
    preview_->setReady(false);
}

void ConnectionWizard::inspectRoom() {
    invalidatePreview();
    const auto request = inspectionRequest_;
    previewStatus_->setText(tr("Inspecting %1…").arg(result_.label));
    previewSettings_->clear();
    participants_->clear();
    previewMemory_->setText(QString::fromStdString(result_.config.shmKey));
    previewSemaphore_->setText(QString::fromStdString(result_.config.semName));
    previewMemory_->setCursorPosition(0);
    previewSemaphore_->setCursorPosition(0);
    refresh_->setEnabled(false);
    if (!inspectionThread_) {
        inspectionThread_ = new QThread(this);
        inspector_ = new RoomSession(0);
        inspector_->moveToThread(inspectionThread_);
        connect(inspectionThread_, &QThread::finished, inspector_, &QObject::deleteLater);
        connect(inspector_, &RoomSession::inspected, this,
            [this](quint64 request, const RoomInfo& info, const QString& error) {
                if (request != inspectionRequest_ || currentId() != 4) return;
                refresh_->setEnabled(true);
                if (!error.isEmpty()) {
                    previewStatus_->setText(error + tr(" Check the room name, refresh, or go Back to create a new room."));
                    return;
                }
                previewStatus_->setText(tr("%1\nParticipants: %2 · Updated %3")
                    .arg(result_.label).arg(info.participants.size()).arg(QDateTime::currentDateTime().toString("HH:mm:ss")));
                previewSettings_->setText(tr("Shared Memory · Capacity %1 participants · %2 retained records · %3 bytes per message")
                    .arg(info.maxUsers).arg(info.maxMessages).arg(info.maxMessageBytes));
                for (const auto& user : info.participants)
                    participants_->addItem(QString::fromStdString(user));
                const bool full = static_cast<int>(info.participants.size()) >= info.maxUsers;
                if (full) previewStatus_->setText(tr("This room is full. Refresh after a participant leaves."));
                preview_->setReady(!full);
            }, Qt::QueuedConnection);
        inspectionThread_->start();
    }
    const auto spec = result_;
    auto* inspector = inspector_;
    QMetaObject::invokeMethod(inspector, [inspector, request, spec] { inspector->inspect(request, spec); });
}
