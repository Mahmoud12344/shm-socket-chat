/********************************************************************************
** Form generated from reading UI file 'MainWindow.ui'
**
** Created by: Qt User Interface Compiler version 6.11.2
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_MAINWINDOW_H
#define UI_MAINWINDOW_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_MainWindow
{
public:
    QWidget *centralWidget;
    QHBoxLayout *rootLayout;
    QSplitter *workspaceSplitter;
    QWidget *roomSidebar;
    QVBoxLayout *sidebarLayout;
    QPushButton *profileButton;
    QLabel *roomsHeading;
    QListWidget *roomList;
    QPushButton *addRoomButton;
    QStackedWidget *roomStack;
    QWidget *welcomePage;
    QVBoxLayout *welcomeLayout;
    QSpacerItem *welcomeTop;
    QLabel *welcomeTitle;
    QLabel *welcomeText;
    QPushButton *welcomeAddButton;
    QSpacerItem *welcomeBottom;
    QStatusBar *statusbar;

    void setupUi(QMainWindow *MainWindow)
    {
        if (MainWindow->objectName().isEmpty())
            MainWindow->setObjectName("MainWindow");
        centralWidget = new QWidget(MainWindow);
        centralWidget->setObjectName("centralWidget");
        rootLayout = new QHBoxLayout(centralWidget);
        rootLayout->setSpacing(0);
        rootLayout->setObjectName("rootLayout");
        rootLayout->setContentsMargins(0, 0, 0, 0);
        workspaceSplitter = new QSplitter(centralWidget);
        workspaceSplitter->setObjectName("workspaceSplitter");
        workspaceSplitter->setOrientation(Qt::Horizontal);
        workspaceSplitter->setChildrenCollapsible(false);
        roomSidebar = new QWidget(workspaceSplitter);
        roomSidebar->setObjectName("roomSidebar");
        sidebarLayout = new QVBoxLayout(roomSidebar);
        sidebarLayout->setObjectName("sidebarLayout");
        sidebarLayout->setContentsMargins(10, 10, 10, 10);
        profileButton = new QPushButton(roomSidebar);
        profileButton->setObjectName("profileButton");

        sidebarLayout->addWidget(profileButton);

        roomsHeading = new QLabel(roomSidebar);
        roomsHeading->setObjectName("roomsHeading");

        sidebarLayout->addWidget(roomsHeading);

        roomList = new QListWidget(roomSidebar);
        roomList->setObjectName("roomList");
        roomList->setMinimumSize(QSize(140, 0));
        roomList->setTextElideMode(Qt::ElideRight);
        roomList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

        sidebarLayout->addWidget(roomList);

        addRoomButton = new QPushButton(roomSidebar);
        addRoomButton->setObjectName("addRoomButton");

        sidebarLayout->addWidget(addRoomButton);

        workspaceSplitter->addWidget(roomSidebar);
        roomStack = new QStackedWidget(workspaceSplitter);
        roomStack->setObjectName("roomStack");
        welcomePage = new QWidget();
        welcomePage->setObjectName("welcomePage");
        welcomeLayout = new QVBoxLayout(welcomePage);
        welcomeLayout->setObjectName("welcomeLayout");
        welcomeTop = new QSpacerItem(0, 40, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        welcomeLayout->addItem(welcomeTop);

        welcomeTitle = new QLabel(welcomePage);
        welcomeTitle->setObjectName("welcomeTitle");
        welcomeTitle->setAlignment(Qt::AlignCenter);

        welcomeLayout->addWidget(welcomeTitle);

        welcomeText = new QLabel(welcomePage);
        welcomeText->setObjectName("welcomeText");
        welcomeText->setWordWrap(true);
        welcomeText->setAlignment(Qt::AlignCenter);

        welcomeLayout->addWidget(welcomeText);

        welcomeAddButton = new QPushButton(welcomePage);
        welcomeAddButton->setObjectName("welcomeAddButton");

        welcomeLayout->addWidget(welcomeAddButton);

        welcomeBottom = new QSpacerItem(0, 40, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        welcomeLayout->addItem(welcomeBottom);

        roomStack->addWidget(welcomePage);
        workspaceSplitter->addWidget(roomStack);

        rootLayout->addWidget(workspaceSplitter);

        MainWindow->setCentralWidget(centralWidget);
        statusbar = new QStatusBar(MainWindow);
        statusbar->setObjectName("statusbar");
        MainWindow->setStatusBar(statusbar);

        retranslateUi(MainWindow);

        QMetaObject::connectSlotsByName(MainWindow);
    } // setupUi

    void retranslateUi(QMainWindow *MainWindow)
    {
        MainWindow->setWindowTitle(QCoreApplication::translate("MainWindow", "OS Chat", nullptr));
        profileButton->setText(QCoreApplication::translate("MainWindow", "Set display name", nullptr));
        roomsHeading->setText(QCoreApplication::translate("MainWindow", "Rooms", nullptr));
        addRoomButton->setText(QCoreApplication::translate("MainWindow", "Add room\342\200\246", nullptr));
        welcomeTitle->setText(QCoreApplication::translate("MainWindow", "Start a conversation", nullptr));
        welcomeText->setText(QCoreApplication::translate("MainWindow", "Open a room to chat. Your conversations stay available during this app session.", nullptr));
        welcomeAddButton->setText(QCoreApplication::translate("MainWindow", "Open a room\342\200\246", nullptr));
    } // retranslateUi

};

namespace Ui {
    class MainWindow: public Ui_MainWindow {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_MAINWINDOW_H
