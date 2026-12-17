#include "Theme.h"

#include <QApplication>
#include <QIcon>
#include <QPainter>
#include <QPalette>

namespace Theme {

QIcon presenceIcon(bool online) {
    QPixmap pixmap(16, 16);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(online ? QColor("#83b89a") : QColor("#89929a"));
    painter.drawEllipse(QRectF(4, 4, 8, 8));
    return QIcon(pixmap);
}

void apply(QApplication& app) {
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#292d31"));
    palette.setColor(QPalette::WindowText, QColor("#e4e8eb"));
    palette.setColor(QPalette::Base, QColor("#1e2225"));
    palette.setColor(QPalette::AlternateBase, QColor("#282d32"));
    palette.setColor(QPalette::Text, palette.windowText().color());
    palette.setColor(QPalette::Button, QColor("#33393e"));
    palette.setColor(QPalette::ButtonText, palette.windowText().color());
    palette.setColor(QPalette::Highlight, QColor("#405e76"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::PlaceholderText, QColor("#a0a8af"));
    palette.setColor(QPalette::ToolTipBase, palette.window().color());
    palette.setColor(QPalette::ToolTipText, palette.windowText().color());
    for (auto role : {QPalette::ButtonText, QPalette::WindowText, QPalette::Text})
        palette.setColor(QPalette::Disabled, role, QColor("#959da4"));
    app.setPalette(palette);
    app.setStyleSheet(QStringLiteral(R"(
        #serverWindow QGroupBox { border: 1px solid #41474c; border-radius: 4px; margin-top: 10px; padding-top: 7px; }
        #serverWindow QGroupBox::title { subcontrol-origin: margin; padding: 0 5px; }
        #serverWindow QPlainTextEdit, #serverWindow QTableWidget { background: palette(base); border: 1px solid #41474c; }
        #serverWindow QHeaderView::section { background: #2b3035; color: palette(window-text); border: none; border-bottom: 1px solid #41474c; padding: 6px; }
        QLabel#serverTitle { font-weight: bold; }
        QLabel#serverNotice { color: #e1b79c; }
        QWidget#roomSidebar { background: #262b2f; }
        QWidget#roomHeader { background: #292d31; border-bottom: 1px solid #41474c; }
        QLabel#roomTitle, QLabel#roomsHeading, QLabel#welcomeTitle { font-weight: bold; }
        QLabel#roomNotice, QLabel#wizardError { color: #e1b79c; }
        QListWidget::item:selected { background: #364d60; color: #f0f2f4; border-radius: 4px; }
        QListWidget::item:hover:!selected { background: #30373d; }
        QToolButton { padding: 5px; }
        QFrame#connectionFrame, QFrame#composerFrame { background: palette(window); }
        QLabel#chatTitleLabel, QLabel#usersTitleLabel {
            background: #262b2f; border-bottom: 1px solid #41474c;
            padding: 9px 14px; font-weight: bold;
        }
        #chatContent, QListWidget { background: palette(base); }
        QListWidget { border: none; padding: 4px; }
        QListWidget::item { padding: 6px 4px; }
        QListWidget#previewParticipants { min-height: 3em; max-height: 6em; }
        QSplitter::handle { background: #41474c; }
        QPushButton, QComboBox, QLineEdit, QSpinBox {
            border: 1px solid #535b62; border-radius: 4px; padding: 5px 8px;
        }
        QPushButton, QComboBox { background: palette(button); }
        QLineEdit, QSpinBox { background: palette(base); }
        QPushButton:hover, QComboBox:hover { background: #40484f; }
        QPushButton:pressed, QComboBox:on { background: #262d32; }
        QPushButton#sendButton:enabled { background: #395770; }
        QPushButton#sendButton:hover:enabled { background: #456780; }
        QPushButton#sendButton:pressed:enabled { background: #304a60; }
        QPushButton:disabled, QComboBox:disabled, QLineEdit:disabled, QSpinBox:disabled {
            background: #2c3034; color: #959da4; border-color: #40464b;
        }
        QPushButton:focus, QComboBox:focus, QLineEdit:focus, QSpinBox:focus {
            border-color: #95b5ce;
        }
        QFrame#bubble[kind="other"] { background: #292e33; border: 1px solid #40474e; border-radius: 5px; }
        QFrame#bubble[kind="own"] { background: #293d4e; border: 1px solid #446179; border-radius: 5px; }
        QLabel#bubbleHeader { color: #abc8dd; font-weight: bold; }
        QLabel#timeLabel, QLabel#systemText, QLabel#chatEmptyLabel { color: #b0b7bd; }
        QLabel#systemText { font-style: italic; }
        QStatusBar { border-top: 1px solid #41474c; }
        QStatusBar::item { border: none; }
        QStatusBar QLabel { padding: 2px 7px; }
    )"));
}
}
