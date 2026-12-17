#pragma once

#include "SessionStore.h"
#include <QWidget>

class QAction;
class ChatView;
class QLabel;
class QLineEdit;
class QPushButton;
class QListWidget;

class RoomPage : public QWidget {
    Q_OBJECT
public:
    explicit RoomPage(RoomState& room, QWidget* parent = nullptr);
    void refresh();
    void displayMessage(const ChatMessage& message);
    void clearConversation();

signals:
    void sendRequested(const QString& text);
    void disconnectRequested();
    void reconnectRequested();
    void editRequested();
    void detailsRequested();
    void clearRequested();
    void closeRequested();

private:
    RoomState& room_;
    QLabel* title_;
    QLabel* state_;
    QLabel* notice_;
    QLabel* usersTitle_;
    QLabel* rosterNotice_;
    ChatView* chat_;
    QListWidget* users_;
    QLineEdit* composer_;
    QPushButton* send_;
    QPushButton* disconnect_;
    QPushButton* reconnect_;
    QAction* edit_;
};
