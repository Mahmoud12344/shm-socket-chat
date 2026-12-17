// ChatView.h - scrollable message history with rounded chat bubbles.
#pragma once

#include <QDateTime>
#include <QPointer>
#include <QScrollArea>
#include <deque>

class QFrame;
class QLabel;
class QVBoxLayout;
class QWidget;
class QResizeEvent;

class ChatView : public QScrollArea {
    Q_OBJECT
public:
    enum class Kind { Own, Other, System };

    explicit ChatView(QWidget* parent = nullptr);

    // Appends a message. `sender` is ignored for Kind::System.
    void addMessage(Kind kind, const QString& sender, const QString& text, const QDateTime& time);
    void clearMessages();
    int messageCount() const { return static_cast<int>(entries_.size()); }

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    struct Entry {
        QPointer<QWidget> row;
        QPointer<QFrame> bubble;
        int preferredWidth;
        int reservedWidth;
    };

    void sizeBubble(const Entry& entry);
    static QString softWrap(const QString& text);

    static constexpr int kMaxMessages = 1000;  // oldest messages are dropped beyond this

    QWidget* content_ = nullptr;
    QVBoxLayout* layout_ = nullptr;
    QLabel* emptyLabel_ = nullptr;
    std::deque<Entry> entries_;
    bool stickToBottom_ = true;
};
