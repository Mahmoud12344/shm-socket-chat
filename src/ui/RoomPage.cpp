#include "RoomPage.h"
#include "ChatView.h"
#include "Theme.h"
#include <QDateTime>
#include <QMenu>
#include <QToolButton>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>

RoomPage::RoomPage(RoomState& room, QWidget* parent) : QWidget(parent), room_(room) {
    setObjectName(QString("roomPage_%1").arg(room.id));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto* header = new QWidget;
    header->setObjectName("roomHeader");
    auto* headerLayout = new QHBoxLayout(header);
    title_ = new QLabel;
    title_->setObjectName("roomTitle");
    title_->setMinimumWidth(0);
    title_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    title_->setTextFormat(Qt::PlainText);
    state_ = new QLabel;
    headerLayout->addWidget(title_, 1);
    headerLayout->addWidget(state_);
    auto* details = new QPushButton(tr("Details"));
    details->setObjectName("detailsButton");
    reconnect_ = new QPushButton(tr("Reconnect"));
    reconnect_->setObjectName("reconnectButton");
    disconnect_ = new QPushButton(tr("Disconnect"));
    disconnect_->setObjectName("disconnectButton");
    auto* more = new QToolButton;
    more->setObjectName("roomActionsButton");
    more->setText(tr("More"));
    more->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(more);
    edit_ = menu->addAction(tr("Connection settings…"));
    edit_->setObjectName("editRoomAction");
    auto* clear = menu->addAction(tr("Clear conversation"));
    clear->setObjectName("clearRoomAction");
    menu->addSeparator();
    auto* close = menu->addAction(tr("Close room"));
    close->setObjectName("closeRoomAction");
    more->setMenu(menu);
    headerLayout->addWidget(details);
    headerLayout->addWidget(reconnect_);
    headerLayout->addWidget(disconnect_);
    headerLayout->addWidget(more);
    root->addWidget(header);
    notice_ = new QLabel;
    notice_->setObjectName("roomNotice");
    notice_->setTextFormat(Qt::PlainText);
    notice_->setWordWrap(true);
    notice_->setMargin(10);
    root->addWidget(notice_);
    auto* splitter = new QSplitter;
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(2);
    auto* conversation = new QWidget;
    auto* layout = new QVBoxLayout(conversation);
    layout->setContentsMargins(0, 0, 0, 0);
    chat_ = new ChatView;
    chat_->setObjectName("chatView");
    layout->addWidget(chat_, 1);
    auto* composer = new QFrame;
    composer->setObjectName("composerFrame");
    auto* composerLayout = new QHBoxLayout(composer);
    composer_ = new QLineEdit(room.draft);
    composer_->setObjectName("messageEdit");
    composer_->setMaxLength(1000);
    send_ = new QPushButton(tr("Send"));
    send_->setObjectName("sendButton");
    composerLayout->addWidget(composer_, 1);
    composerLayout->addWidget(send_);
    layout->addWidget(composer);
    splitter->addWidget(conversation);
    auto* people = new QWidget;
    auto* peopleLayout = new QVBoxLayout(people);
    peopleLayout->setContentsMargins(0, 0, 0, 0);
    usersTitle_ = new QLabel;
    usersTitle_->setObjectName("usersTitleLabel");
    users_ = new QListWidget;
    users_->setObjectName("usersList");
    users_->setMinimumWidth(130);
    peopleLayout->addWidget(usersTitle_);
    rosterNotice_ = new QLabel(tr("Participant information is unavailable."));
    rosterNotice_->setObjectName("rosterNotice");
    rosterNotice_->setWordWrap(true);
    rosterNotice_->setMargin(10);
    peopleLayout->addWidget(rosterNotice_);
    peopleLayout->addWidget(users_, 1);
    splitter->addWidget(people);
    splitter->setStretchFactor(0, 1);
    splitter->setSizes({700, 190});
    root->addWidget(splitter, 1);

    connect(composer_, &QLineEdit::textChanged, this, [this](const QString& text) { room_.draft = text; });
    auto submit = [this] {
        if (room_.sending || room_.status != RoomStatus::Connected) return;
        const QString text = composer_->text().trimmed();
        if (text.isEmpty()) return;
        emit sendRequested(text);
    };
    connect(send_, &QPushButton::clicked, this, submit);
    connect(composer_, &QLineEdit::returnPressed, this, submit);
    connect(details, &QPushButton::clicked, this, &RoomPage::detailsRequested);
    connect(edit_, &QAction::triggered, this, &RoomPage::editRequested);
    connect(reconnect_, &QPushButton::clicked, this, &RoomPage::reconnectRequested);
    connect(disconnect_, &QPushButton::clicked, this, &RoomPage::disconnectRequested);
    connect(clear, &QAction::triggered, this, &RoomPage::clearRequested);
    connect(close, &QAction::triggered, this, &RoomPage::closeRequested);
    for (const auto& message : room.history) displayMessage(message);
    refresh();
}

void RoomPage::displayMessage(const ChatMessage& message) {
    auto kind = ChatView::Kind::Other;
    if (message.isSystem) kind = ChatView::Kind::System;
    else if (message.ownWrite) kind = ChatView::Kind::Own;
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(message.observedAt.time_since_epoch()).count();
    chat_->addMessage(kind, QString::fromStdString(message.sender), QString::fromStdString(message.text),
                      QDateTime::fromMSecsSinceEpoch(millis));
}

void RoomPage::clearConversation() { chat_->clearMessages(); }

void RoomPage::refresh() {
    title_->setText(room_.spec.label);
    title_->setToolTip(room_.spec.label);
    state_->setText(statusName(room_.status));
    notice_->setText(room_.error);
    notice_->setVisible(!room_.error.isEmpty());
    const bool connected = room_.status == RoomStatus::Connected;
    const bool idle = room_.status == RoomStatus::Disconnected || room_.status == RoomStatus::Failed;
    disconnect_->setVisible(connected);
    disconnect_->setEnabled(connected);
    reconnect_->setVisible(!connected);
    reconnect_->setEnabled(idle);
    reconnect_->setText(room_.status == RoomStatus::Failed ? tr("Retry") : tr("Reconnect"));
    edit_->setEnabled(idle);
    composer_->setEnabled(connected && !room_.sending);
    send_->setEnabled(connected && !room_.sending);
    send_->setText(room_.sending ? tr("Sending…") : tr("Send"));
    composer_->setPlaceholderText(connected ? tr("Message this room · Enter to send") : tr("Connect to send a message"));
    if (composer_->text() != room_.draft) composer_->setText(room_.draft);
    usersTitle_->setText(room_.rosterKnown ? tr("Online users (%1)").arg(room_.users.size()) : tr("Participants"));
    users_->setVisible(room_.rosterKnown);
    rosterNotice_->setVisible(!room_.rosterKnown);
    // Roster identity is a name in the existing contract; duplicate names remain unlabelled.
    QStringList displayed;
    const QString own = QString::fromStdString(room_.spec.config.username);
    for (const auto& user : room_.users)
        displayed.append(user == own && room_.users.count(own) == 1 ? tr("%1 (you)").arg(user) : user);
    QStringList current;
    for (int i = 0; i < users_->count(); ++i) current.append(users_->item(i)->text());
    if (current != displayed) {
        users_->clear();
        for (const auto& user : displayed) users_->addItem(new QListWidgetItem(Theme::presenceIcon(true), user));
    }
}
