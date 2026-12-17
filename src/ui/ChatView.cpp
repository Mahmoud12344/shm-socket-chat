#include "ChatView.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QResizeEvent>
#include <QScrollBar>
#include <QVBoxLayout>
#include <algorithm>

ChatView::ChatView(QWidget* parent) : QScrollArea(parent) {
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    viewport()->setAutoFillBackground(false);

    content_ = new QWidget;
    content_->setObjectName(QStringLiteral("chatContent"));
    layout_ = new QVBoxLayout(content_);
    layout_->setContentsMargins(16, 16, 16, 16);
    layout_->setSpacing(10);
    layout_->setSizeConstraint(QLayout::SetMinAndMaxSize);

    emptyLabel_ = new QLabel(tr("No messages yet."), content_);
    emptyLabel_->setObjectName(QStringLiteral("chatEmptyLabel"));
    emptyLabel_->setAlignment(Qt::AlignCenter);
    layout_->addWidget(emptyLabel_, 1);
    layout_->addStretch(1);
    setWidget(content_);

    // Follow new content while the user is at the bottom; stop following once
    // they scroll up to read older messages.
    connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, [this](int, int max) {
        if (stickToBottom_) verticalScrollBar()->setValue(max);
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        stickToBottom_ = value >= verticalScrollBar()->maximum() - 4;
    });
}

QString ChatView::softWrap(const QString& text) {
    // QLabel cannot break very long words; insert zero-width spaces so it can.
    QString out;
    out.reserve(text.size() + text.size() / 24);
    int run = 0;
    for (const QChar c : text) {
        out.append(c);
        run = (c.isSpace() || c == QLatin1Char('\n')) ? 0 : run + 1;
        if (run >= 24) {
            out.append(QChar(0x200B));
            run = 0;
        }
    }
    return out;
}

void ChatView::addMessage(Kind kind, const QString& sender, const QString& text,
                          const QDateTime& time) {
    emptyLabel_->hide();
    if (kind == Kind::Own) stickToBottom_ = true;

    const QString stamp = time.toString(QStringLiteral("HH:mm:ss"));

    auto* row = new QWidget(content_);
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);

    auto* bubble = new QFrame(row);
    bubble->setObjectName(QStringLiteral("bubble"));
    auto* v = new QVBoxLayout(bubble);
    v->setSpacing(3);

    auto* timestamp = new QLabel(stamp, row);
    timestamp->setObjectName(QStringLiteral("timeLabel"));
    if (kind == Kind::System) {
        v->setContentsMargins(0, 3, 0, 3);
        auto* label = new QLabel(softWrap(text), bubble);
        label->setObjectName(QStringLiteral("systemText"));
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        v->addWidget(label);
        h->addWidget(bubble);
        h->addStretch();
        h->addWidget(timestamp, 0, Qt::AlignTop);
    } else {
        const bool own = kind == Kind::Own;
        bubble->setProperty("kind", own ? QStringLiteral("own") : QStringLiteral("other"));
        v->setContentsMargins(10, 6, 10, 7);
        auto* header = new QLabel(own ? tr("You (%1)").arg(sender) : sender, bubble);
        header->setWordWrap(true);
        header->setObjectName(QStringLiteral("bubbleHeader"));
        header->setTextFormat(Qt::PlainText);
        auto* body = new QLabel(softWrap(text), bubble);
        body->setObjectName(QStringLiteral("bubbleBody"));
        body->setTextFormat(Qt::PlainText);  // never interpret user text as rich text
        body->setWordWrap(true);
        body->setTextInteractionFlags(Qt::TextSelectableByMouse);
        auto* meta = new QHBoxLayout;
        meta->addWidget(header);
        if (own) {
            meta->addSpacing(10);
            meta->addStretch();
            meta->addWidget(timestamp);
        }
        v->addLayout(meta);
        v->addWidget(body);
        if (kind == Kind::Own) {
            h->addStretch(1);
            h->addWidget(bubble);
        } else {
            h->addWidget(bubble);
            h->addStretch(1);
            h->addWidget(timestamp, 0, Qt::AlignTop);
        }
    }

    // Insert before the trailing stretch.
    layout_->insertWidget(layout_->count() - 1, row);
    int naturalWidth = 0;
    for (const QString& line : text.split(u'\n'))
        naturalWidth = std::max(naturalWidth, fontMetrics().horizontalAdvance(line));
    const int clockWidth = timestamp->sizeHint().width() + 14;
    const int headerWidth = fontMetrics().horizontalAdvance(sender) + (kind == Kind::Own ? clockWidth + 54 : 12);
    entries_.push_back({row, bubble, std::max(naturalWidth, headerWidth) + 24,
                        kind == Kind::Own ? 24 : clockWidth});
    sizeBubble(entries_.back());

    while (static_cast<int>(entries_.size()) > kMaxMessages) {
        if (entries_.front().row) entries_.front().row->deleteLater();
        entries_.pop_front();
    }
}

void ChatView::clearMessages() {
    for (auto& e : entries_) {
        if (e.row) e.row->deleteLater();
    }
    entries_.clear();
    emptyLabel_->show();
    stickToBottom_ = true;
}

void ChatView::sizeBubble(const Entry& entry) {
    const int available = viewport()->width() - 32;
    const int limit = std::min(available - entry.reservedWidth, available * 85 / 100);
    entry.bubble->setFixedWidth(std::clamp(entry.preferredWidth, 1, std::max(1, limit)));
    entry.row->setMinimumHeight(entry.row->layout()->heightForWidth(available));
}

void ChatView::resizeEvent(QResizeEvent* event) {
    QScrollArea::resizeEvent(event);
    for (const auto& entry : entries_) sizeBubble(entry);
}
