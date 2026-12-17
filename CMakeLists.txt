# File:    CMakeLists.txt
# Owner:   Whole Team
# Purpose: Top-level CMake build configuration for the entire OS Chat repository.
# Why:     Lets each team build and run ONLY their own module (or the full app)
#          using BUILD_SOCKET / BUILD_SHM / BUILD_UI options, without needing
#          other teams' code or Qt6 when working on a backend.

cmake_minimum_required(VERSION 3.16)
project(os_chat LANGUAGES CXX)

# Enforce C++17 across all targets so everyone compiles with the same standard.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Enable basic warnings to catch common beginner mistakes early.
add_compile_options(-Wall -Wextra)

# Feature toggles so each team can compile independently.
option(BUILD_SOCKET "Build Socket backend and CLI test" ON)
option(BUILD_SHM "Build Shared Memory backend and CLI test" ON)
option(BUILD_UI "Build Qt6 Widgets GUI" ON)

# Needed for std::thread / POSIX threads on Linux when building either backend.
if(BUILD_SOCKET OR BUILD_SHM OR BUILD_UI)
    find_package(Threads REQUIRED)
endif()

# Static library + standalone CLI test for the Socket team.
if(BUILD_SOCKET)
    add_library(socket_backend STATIC
        src/socket/SocketServer.cpp
        src/socket/SocketClient.cpp
        src/socket/SocketBackend.cpp
    )
    target_include_directories(socket_backend PUBLIC include src/socket src/socket/include)
    target_link_libraries(socket_backend PUBLIC Threads::Threads)

    add_executable(test_socket cli_tests/test_socket.cpp)
    target_link_libraries(test_socket PRIVATE socket_backend)

    add_executable(test_socket_client cli_tests/test_socket_client.cpp)
    target_link_libraries(test_socket_client PRIVATE socket_backend)
    add_executable(test_server_runtime cli_tests/test_server_runtime.cpp)
    target_link_libraries(test_server_runtime PRIVATE socket_backend)
endif()

# Static library + standalone CLI test for the Shared Memory team.
if(BUILD_SHM)
    add_library(shm_backend STATIC
        src/shm/ShmSync.cpp
        src/shm/ShmBackend.cpp
    )
    target_include_directories(shm_backend PUBLIC include src/shm)
    # Link `rt` for POSIX shm_open / sem_open compatibility on Linux.
    target_link_libraries(shm_backend PUBLIC Threads::Threads rt)

    add_executable(test_shm cli_tests/test_shm.cpp)
    target_link_libraries(test_shm PRIVATE shm_backend)

    add_executable(test_shm_contract EXCLUDE_FROM_ALL
        cli_tests/test_shm_contract.cpp)
    target_link_libraries(test_shm_contract PRIVATE shm_backend)
endif()

# Qt6 Widgets GUI: automatically built once src/ui/main.cpp, MainWindow.h/.cpp/.ui exist.
# Skipped cleanly before those files are created (or when Qt6 is missing in `make all`).
if(BUILD_UI)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/main.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/MainWindow.cpp"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/MainWindow.h"
       AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/MainWindow.ui")
        if(NOT BUILD_SOCKET AND NOT BUILD_SHM)
            find_package(Qt6 COMPONENTS Widgets REQUIRED)
        else()
            find_package(Qt6 COMPONENTS Widgets QUIET)
        endif()

        if(Qt6_FOUND)
            set(OS_CHAT_UI_SOURCES
                src/ui/ChatView.cpp
                src/ui/Theme.cpp
                src/ui/SessionStore.cpp
                src/ui/ConnectionWizard.cpp
                src/ui/RoomSession.cpp
                src/ui/RoomPage.cpp
                src/ui/MainWindow.cpp
                src/ui/MainWindow.h
                src/ui/MainWindow.ui
            )
            add_executable(os_chat_gui src/ui/main.cpp ${OS_CHAT_UI_SOURCES})
            add_executable(test_room_workspace EXCLUDE_FROM_ALL
                ui_tests/test_room_workspace.cpp ${OS_CHAT_UI_SOURCES})
            set_target_properties(test_room_workspace PROPERTIES AUTOMOC ON AUTOUIC ON)
            target_include_directories(test_room_workspace PRIVATE include src/ui)
            target_link_libraries(test_room_workspace PRIVATE Qt6::Widgets Threads::Threads)
            # AUTOMOC handles Q_OBJECT/signals/slots; AUTOUIC turns MainWindow.ui into ui_MainWindow.h.
            set_target_properties(os_chat_gui PROPERTIES AUTOMOC ON AUTOUIC ON)
            target_include_directories(os_chat_gui PRIVATE include src/ui src/ui/include)
            target_link_libraries(os_chat_gui PRIVATE Qt6::Widgets Threads::Threads)

            if(BUILD_SOCKET)
                set(OS_CHAT_SERVER_SOURCES
                    src/ui/ServerWindow.cpp src/ui/include/ServerWindow.h
                    src/ui/ServerSession.cpp src/ui/include/ServerSession.h)
                target_sources(os_chat_gui PRIVATE ${OS_CHAT_SERVER_SOURCES})
                target_link_libraries(os_chat_gui PRIVATE socket_backend)
                target_compile_definitions(os_chat_gui PRIVATE HAS_SOCKET_BACKEND)
                add_executable(test_server_console EXCLUDE_FROM_ALL
                    ui_tests/test_server_console.cpp ${OS_CHAT_UI_SOURCES} ${OS_CHAT_SERVER_SOURCES})
                set_target_properties(test_server_console PROPERTIES AUTOMOC ON AUTOUIC ON)
                target_include_directories(test_server_console PRIVATE include src/ui src/ui/include)
                target_link_libraries(test_server_console PRIVATE Qt6::Widgets Threads::Threads socket_backend)
                target_compile_definitions(test_server_console PRIVATE HAS_SOCKET_BACKEND)
                if(BUILD_SHM)
                    target_link_libraries(test_server_console PRIVATE shm_backend)
                    target_compile_definitions(test_server_console PRIVATE HAS_SHM_BACKEND)
                endif()
            endif()

            if(BUILD_SHM)
                target_link_libraries(os_chat_gui PRIVATE shm_backend)
                target_compile_definitions(os_chat_gui PRIVATE HAS_SHM_BACKEND)
            endif()
        else()
            message(STATUS "Qt6Widgets not found — skipping os_chat_gui (install qt6-qtbase-devel / qt6-base-dev to build the GUI)")
        endif()
    else()
        message(STATUS "UI files not created yet (see src/ui/UI_SPEC.md) — skipping os_chat_gui")
    endif()
endif()
