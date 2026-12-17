// main.cpp - OS Chat GUI entry point.
#include <QApplication>

#include "BackendRegistry.h"
#include "MainWindow.h"
#include "Theme.h"
#include "MockBackend.h"

#ifdef HAS_SHM_BACKEND
#include "ShmBackend.h"
#endif
#ifdef HAS_SOCKET_BACKEND
#include "SocketBackend.h"
#endif

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    Theme::apply(app);
    QApplication::setApplicationName(QStringLiteral("OS Chat"));
    QApplication::setApplicationDisplayName(QStringLiteral("OS Chat"));
    QApplication::setOrganizationName(QStringLiteral("OS Project"));

    oschat::BackendRegistry::instance().registerFactory(
        oschat::BackendKind::Mock, [] { return std::make_unique<oschat::MockBackend>(); });

#ifdef HAS_SHM_BACKEND
    oschat::BackendRegistry::instance().registerFactory(
        oschat::BackendKind::SharedMemory, [] { return std::make_unique<ShmBackend>(); });
#endif

#ifdef HAS_SOCKET_BACKEND
    oschat::BackendRegistry::instance().registerFactory(
        oschat::BackendKind::Sockets, [] { return std::make_unique<SocketBackend>(); });
#endif
    MainWindow window;
    window.show();
    return app.exec();
}
