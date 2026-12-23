# OS Chat

OS Chat is a C++17 and Qt 6 desktop app for Linux. Open a room over **TCP** to chat across computers, or use **POSIX shared memory** to connect processes on the same machine. Each room has its own backend, so you can try both in one window.

![Maya sends Hi through either a TCP server or a shared ring that Omar polls, depending on the room mode.](docs/diagrams/overview.svg)

[Install dependencies](#11-requirements) · [Build and run](#12-build-and-run) · [Try two clients](#try-two-clients) · [Trace a message](#6-how-messages-travel)

With Qt 6 Widgets, CMake 3.16+, GNU Make and a C++17 compiler installed, run `make run` from the repository root. Choose **Mock** to explore the interface on your own.

## Contents

- [1. Project Overview](#1-project-overview)
- [2. Features](#2-features)
- [3. Communication Modes](#3-communication-modes)
- [4. Technologies and Concepts](#4-technologies-and-concepts)
- [5. System Architecture](#5-system-architecture)
- [6. How Messages Travel](#6-how-messages-travel)
- [7. Shared Memory Design](#7-shared-memory-design)
- [8. Socket Design](#8-socket-design)
- [9. GUI and Threading Model](#9-gui-and-threading-model)
- [10. Repository Structure](#10-repository-structure)
- [11. Requirements](#11-requirements)
- [12. Build and Run](#12-build-and-run)
- [13. Running Tests](#13-running-tests)
- [14. Configuration and Limits](#14-configuration-and-limits)
- [15. Troubleshooting](#15-troubleshooting)
- [16. Scope and Limitations](#16-scope-and-limitations)
- [17. Further Documentation](#17-further-documentation)

---

## 1. Project Overview

This operating systems project explores inter-process communication (IPC). Send the same text in two rooms and the GUI makes the same call to [`IChatBackend`](include/IChatBackend.h). What changes is who delivers it. A TCP server forwards a line to each client. In shared memory, each process checks a common buffer for new records.

A third mode, **Mock**, simulates participants inside the application. It works even when both IPC backends are disabled at build time.

## 2. Features

- Qt 6 desktop application with a multi-room workspace.
- Connection wizard for selecting a backend and entering its connection settings.
- Mock, TCP socket, and POSIX shared-memory communication modes.
- TCP server console for starting and monitoring a server and its connected clients.
- Group chat with message and system-event display.
- Participant lists in Mock and shared-memory rooms, plus connection and message counters. TCP clients do not receive a roster.
- Backend callbacks for incoming messages, participant updates, statistics, and connection loss.
- Background worker threads for blocking communication tasks, with queued delivery to Qt UI objects.
- Shared-memory room inspection before joining.
- Shared-memory ring buffer with sequence numbers and a fixed capacity.
- Semaphore-protected shared-memory operations and timed lock acquisition.
- CMake options to build individual backends or the integrated application.
- CLI and Qt-based test targets.

## 3. Communication Modes

| Mode | Communication scope | Main mechanism | When to use it |
|---|---|---|---|
| Mock | Current application instance | In-process C++ implementation | Explore the UI without external processes |
| Sockets | Local network or across reachable machines | TCP over IPv4 | Chat between computers or separate terminals |
| Shared Memory | Processes on the same Linux machine | POSIX `shm_open`/`mmap` + named semaphore | Explore local IPC and synchronization |

### Mock mode

Mock simulates replies and participant changes in one application instance. Use it to test the UI without starting a second process.

### Socket mode

The **Server Console** starts and monitors the TCP server. Participants connect to its IPv4 address and port. To chat from the host machine, select **Open local client** in the console.

### Shared-memory mode

All participants must run on the same Linux machine and use the same shared-memory key and semaphore name. One process creates the room and other processes join it. The shared region stores participant slots and a bounded message ring buffer. A named semaphore coordinates access to shared data.

## 4. Technologies and Concepts

| Technology / API | Where it is used | Purpose |
|---|---|---|
| C++17 | Entire codebase | Main implementation language |
| Qt 6 Widgets | `src/ui/` | Desktop windows, dialogs, controls, and event handling |
| CMake | `CMakeLists.txt` | Configures targets and build options |
| GNU Make | `Makefile` | Convenient build, test, and run commands |
| POSIX TCP sockets | `src/socket/` | IPv4 client/server communication |
| POSIX shared memory | `src/shm/` | Shared memory object creation and mapping |
| POSIX named semaphores | `src/shm/` | Synchronization between processes |
| `std::thread` | Socket and SHM backends | Background accept/read loops and worker execution |
| `std::mutex` / atomics | Backend implementations | Protect shared in-process state and coordinate threads |
| `QThread`, signals and queued calls | `src/ui/` | Safely communicate between worker and GUI threads |
| CMake AUTOMOC/AUTOUIC | GUI targets | Qt meta-object processing and `.ui` compilation |

## 5. System Architecture

Each Qt room delegates connection and send operations to a [`RoomSession`](src/ui/RoomSession.cpp) worker. The worker uses one implementation of `IChatBackend` for the life of the connection.

![RoomSession calls IChatBackend. The selected implementation is SocketBackend, ShmBackend or MockBackend.](docs/diagrams/architecture.svg)

The diagram shows a build with both IPC backends enabled. Hosting a TCP server follows a separate path through [`ServerWindow`](src/ui/ServerWindow.cpp) and [`ServerSession`](src/ui/ServerSession.cpp).

### Shared backend contract

`include/IChatBackend.h` defines the data structures and abstract interface used by the GUI and backend implementations.

- `ConnectionConfig` carries the username and mode-specific settings (socket host/client information or shared-memory names and creation options).
- `ChatMessage` represents a normal chat line or a system notification.
- `Telemetry` carries message counters, online-user count, optional latency, and a detail string.
- `RoomInfo` describes a room discovered before joining, including participants and capacity information.
- `IChatBackend` defines session operations such as `connectSession`, `inspectRoom`, `sendMessage`, `trySendMessage`, `isConnected`, `disconnectSession`, and `lastError`.
- Callback members report messages, participant changes, telemetry/statistics, and unexpected connection loss.

### Backend registry

`include/BackendRegistry.h` provides a thread-safe registry of backend factories. The GUI requests a backend by `BackendKind` (`Mock`, `Sockets`, or `SharedMemory`) without directly constructing transport-specific classes throughout the UI.

At startup, `src/ui/main.cpp` registers the Mock backend and conditionally registers the socket and shared-memory backends when those implementations were included in the build. The `HAS_SOCKET_BACKEND` and `HAS_SHM_BACKEND` compile definitions control those registrations.

## 6. How Messages Travel

When Maya presses **Send**, her room worker calls `trySendMessage`. The following examples assume Maya and Omar have already joined the same room.

### Socket message flow

![Maya sends a newline-terminated line to SocketServer. It forwards the line to Omar and echoes it to Maya.](docs/diagrams/tcp.svg)

[`SocketServer`](src/socket/SocketServer.cpp) buffers bytes until a newline arrives. It then sends the complete line to all active clients, **including the sender**. The arrows show one possible delivery order. The console displays server events and counters separately.

### Shared-memory message flow

![Maya locks the semaphore, writes a slot, advances writeSeq and unlocks. Omar polls, copies unseen records and unlocks before notifying Qt.](docs/diagrams/shm.svg)

[`ShmBackend`](src/shm/ShmBackend.cpp) publishes the sequence number only after the slot is complete. Each reader copies unseen records while holding the semaphore and releases it before invoking callbacks. A slow UI update therefore leaves the ring available to other processes.

## 7. Shared Memory Design

The [shared-memory backend](src/shm/ShmBackend.cpp) maps a room into each participant’s address space. A [named semaphore](src/shm/ShmSync.cpp) protects access to the shared data.

### Room lifecycle

![Create or join a mapped room, register a participant and start reading. On a clean exit, only the last user unlinks the shared resources.](docs/diagrams/lifecycle.svg)

This shows a successful join and clean disconnect. A full room rejects new participants. If the lock times out during disconnect, the backend releases its local handles and skips the shared cleanup.

### POSIX operations

1. `sem_open()` opens or creates the named semaphore. `sem_timedwait()` acquires it with a timeout.
2. `shm_open()` creates or opens the shared object. For a new, empty room, `ftruncate()` sets its size.
3. `mmap()` maps the region with `MAP_SHARED`. The backend checks the layout and claims a participant slot.
4. The backend publishes a join notice, releases the semaphore with `sem_post()` and starts the reader.
5. On disconnect, the process stops its reader and tries to reacquire the semaphore. With the lock held, it frees its slot, removes stale entries and checks the remaining count.
6. If no users remain, it calls `shm_unlink()` before unlocking. Each process calls `munmap()`, `close()` and `sem_close()` to release local resources. The last user also calls `sem_unlink()`.

### Shared data layout

`src/shm/ShmLayout.h` defines a fixed-size data structure intended to be mapped by multiple processes. It avoids process-local pointers and dynamic C++ containers inside shared memory.

Current layout constants:

| Constant | Value | Meaning |
|---|---:|---|
| `kShmMaxUsers` | 16 | Maximum participant slots |
| `kShmMaxMessages` | 32 | Number of message slots in the ring buffer |
| `kShmMaxSender` | 32 bytes | Sender/username field size, including the null terminator |
| `kShmMaxText` | 256 bytes | Message field size, including the null terminator |

### Ring buffer and sequence numbers

![A circular buffer with 32 slots. Records 31, 32 and 33 occupy slots 31, 0 and 1 respectively.](docs/diagrams/ring.svg)

The writer stores record `n` in `messages[n % 32]`. Each slot holds a sequence number, sender, text and system flag. **Record 33 overwrites record 1** because both use slot 1. Join and leave notices also consume slots.

A new participant starts at the current `writeSeq` and sees their own join notice. Existing readers track `lastSeenSeq` independently. If more than 32 records arrive between reads, the reader resumes at the oldest retained record.

The layout includes a magic value (`kShmLayoutMagic`) to detect an incompatible shared-memory layout. Participant process IDs are stored so stale entries from processes that have exited can be detected and reaped during room operations.

### Synchronization

`ShmSync` is a small RAII-style wrapper around a POSIX named semaphore. It opens the semaphore, performs a timed lock, unlocks it, and closes/unlinks it as requested. A timeout prevents a participant from waiting forever if the semaphore cannot be acquired; it does not provide robust-mutex owner-death recovery.

### Room inspection

`ShmBackend::inspectRoom()` opens an existing shared-memory object read-only and maps it with `PROT_READ`. It reads room metadata without registering the inspecting process as a participant. This supports showing room information before the user joins.

## 8. Socket Design

The [socket backend](src/socket/SocketBackend.cpp) uses IPv4 TCP sockets.

- `SocketServer` creates a listening socket, binds to the configured address and port, listens for clients, and accepts connections on a background thread.
- Each connected client is handled independently; incoming lines are passed to the server's broadcast path.
- `SocketClient` connects to a server address and port, sends chat lines, and runs a reader thread to receive incoming data.
- `SocketBackend` adapts the lower-level client/server behavior to the common `IChatBackend` contract.
- The server tracks connected clients and exposes a snapshot used by the server console for client and transport diagnostics.

TCP delivers a byte stream. A read can contain part of a line or several lines. The client and server therefore accumulate received bytes and extract complete newline-delimited records. Writes account for partial sends and use `MSG_NOSIGNAL` on the server path to avoid terminating the process when writing to a disconnected peer.

## 9. GUI and Threading Model

The GUI lives in `src/ui/` and is built with Qt 6 Widgets.

- `main.cpp` initializes the Qt application, applies the theme, registers available backends, creates `MainWindow`, and starts the Qt event loop.
- `MainWindow` manages the multi-room workspace and coordinates room/session objects.
- `ConnectionWizard` collects connection settings and supports backend-specific room setup/inspection.
- `RoomPage` and `ChatView` present a room's messages, participants, and controls.
- `RoomSession` owns the backend session work for a room and runs independently of the main window's UI event handling.
- `ServerWindow` provides a dedicated TCP server console; `ServerSession` coordinates server work and periodic snapshots.
- `SessionStore` maintains room/session state for the running application. This state lasts for the current application session.
- `Theme` applies the application styling, while `Validation` contains shared input validation helpers.

### Why worker threads are used

![The GUI queues a send on the room worker. A backend reader emits a message signal that Qt queues for MainWindow.](docs/diagrams/threads.svg)

[`MainWindow`](src/ui/MainWindow.cpp) gives each room a worker on its own `QThread`. A reader callback emits a signal through `RoomSession`. Before displaying the message, the GUI checks that the room still exists, the connection generation matches and the room is not closing.

The server console has its own worker. The server accepts connections on a background thread and handles each client independently.

## 10. Repository Structure

```text
shm-socket-chat/
├── CMakeLists.txt                 # CMake targets, options, and dependencies
├── Makefile                       # Shortcuts for build, run, test, and clean
├── README.md                      # Project documentation
├── .agent/AGENTS.md               # Contributor guidance
├── docs/
│   ├── diagrams/                  # README diagrams in SVG format
│   ├── USER_STORIES.md            # Scope and acceptance criteria
│   ├── SHM_GUI_INTEGRATION.md     # Shared-memory integration notes
│   └── systemDevelopmentGuid.md   # Team handbook
├── include/
│   ├── IChatBackend.h             # Shared data types and backend interface
│   └── BackendRegistry.h          # Backend factory registry
├── src/
│   ├── shm/
│   │   ├── ShmBackend.h/.cpp      # Shared-memory backend lifecycle and messaging
│   │   ├── ShmLayout.h            # Fixed shared-memory data structures
│   │   └── ShmSync.h/.cpp         # Named semaphore wrapper
│   ├── socket/
│   │   ├── SocketBackend.h/.cpp   # IChatBackend adapter for TCP
│   │   ├── SocketClient.h/.cpp    # TCP client and receive loop
│   │   ├── SocketServer.cpp       # TCP server, client handling, and broadcast
│   │   └── include/SocketServer.h # Server declarations and snapshot types
│   └── ui/
│       ├── main.cpp               # Qt application entry point
│       ├── MainWindow.h/.cpp/.ui  # Main multi-room window
│       ├── ConnectionWizard.*     # Connection and room setup wizard
│       ├── RoomPage.*             # Room page presentation
│       ├── ChatView.*             # Chat message view
│       ├── RoomSession.*          # Per-room backend session worker
│       ├── ServerWindow.cpp       # Dedicated server console window
│       ├── ServerSession.cpp      # Server worker/session coordination
│       ├── SessionStore.h/.cpp    # In-memory room state
│       ├── MockBackend.h          # Local mock implementation
│       ├── Theme.*                # UI theme
│       ├── Validation.h           # Input validation helpers
│       ├── include/               # Server UI declarations
│       └── UI_SPEC.md             # UI design notes/specification
├── cli_tests/
│   ├── test_shm.cpp
│   ├── test_shm_contract.cpp
│   ├── test_socket.cpp
│   ├── test_socket_client.cpp
│   └── test_server_runtime.cpp
└── ui_tests/
    ├── test_room_workspace.cpp
    └── test_server_console.cpp
```

## 11. Requirements

The project is designed for Linux and requires CMake 3.16 or newer, a C++17 compiler and POSIX APIs. The shortcuts below use GNU Make.

### Ubuntu / Debian

```bash
sudo apt update
sudo apt install -y build-essential cmake make qt6-base-dev
```

- `build-essential`: compiler and standard build tools.
- `cmake`: project configuration and build generation.
- `make`: runs the repository's shortcut commands.
- `qt6-base-dev`: Qt 6 Widgets development files and CMake package configuration.

For backend-only CLI builds, Qt 6 is not required. The integrated GUI requires Qt 6 Widgets.

### Fedora

```bash
sudo dnf install -y gcc-c++ cmake make qt6-qtbase-devel
```

### Arch Linux

```bash
sudo pacman -S --needed base-devel cmake qt6-base
```

## 12. Build and Run

Run all commands from the repository root (the directory containing `CMakeLists.txt` and `Makefile`).

### Recommended: build and launch the integrated GUI

```bash
make run
```

This configures and builds the integrated targets, then launches `./build/os_chat_gui` when the GUI target was successfully generated. The integrated GUI includes the backend implementations that were enabled in the build.

### Build without launching

```bash
make all
```

The generated files are placed in `build/`.

### Try two clients

**TCP on one computer**

1. Choose **TCP sockets** and **Host a server**. Select **Localhost** and leave the port at `8080`.
2. In the server console, choose **Open local client** and enter a display name.
3. Start `./build/os_chat_gui` in another terminal. Choose **TCP sockets** and **Join a server**. Connect to `127.0.0.1` on port `8080` with a different display name.
4. Send a message. Both clients should display it. The server console should report the broadcast.

**Shared memory on one computer**

1. Choose **Shared Memory** and **Create a new room**. Name it `Project team`.
2. In a second application instance, choose **Shared Memory** and **Join room**. Enter the same name and check the participant preview before joining.
3. Send a message from either window. Close both rooms to release the shared resources.

### Build the Shared Memory backend only

```bash
make shm
```

This configures `build_shm/`, builds the SHM library and `test_shm`, and starts the interactive SHM client. Run `./build_shm/test_shm` in a second terminal to exchange messages. Enter `/quit` in each terminal to exit.

### Build the Socket backend only

```bash
make socket-test
```

This configures `build_socket/`, builds the socket library and `test_socket`, and runs the socket server smoke test. `make socket` is an alias.

### Build the UI with the Mock backend only

```bash
make ui
```

This configures `build_ui/` with socket and shared-memory backends disabled, builds the Qt GUI with Mock mode, and launches it.

### Clean generated build directories

```bash
make clean
```

This removes `build/`, `build_socket/`, `build_shm/`, and `build_ui/`. It does not remove source files.

### Equivalent CMake commands

For a manual integrated build:

```bash
cmake -S . -B build \
  -DBUILD_SOCKET=ON \
  -DBUILD_SHM=ON \
  -DBUILD_UI=ON
cmake --build build -j"$(nproc)"
./build/os_chat_gui
```

The CMake options are:

| Option | Default | Description |
|---|---|---|
| `BUILD_SOCKET` | `ON` | Build the socket backend and its CLI tests |
| `BUILD_SHM` | `ON` | Build the shared-memory backend and its CLI test |
| `BUILD_UI` | `ON` | Build the Qt 6 GUI if Qt 6 Widgets is available |

When building the GUI with both real backends disabled, the application uses Mock mode only. When a backend is disabled at configure time, it is not registered in the GUI.

## 13. Running Tests

Run `make socket-test` for the automated TCP broadcast smoke test. The `make shm` shortcut opens the [interactive shared-memory client](#build-the-shared-memory-backend-only). Use `test_shm_contract` for automated SHM checks.

Run `make all` once to configure the integrated `build/` directory, then build the focused checks you need.

```bash
# Socket client test and server runtime test
cmake --build build --target test_socket_client test_server_runtime

# Shared-memory contract test (excluded from the default build)
cmake --build build --target test_shm_contract

# Qt UI tests (require Qt 6 and the corresponding UI/backend targets)
cmake --build build --target test_room_workspace test_server_console
```

Run the resulting executables from the repository root:

```bash
./build/test_socket_client
./build/test_server_runtime
./build/test_shm_contract
./build/test_room_workspace
./build/test_server_console
```

Some test executables are integration-style tests and may create local IPC objects or open local TCP ports while running. Run them in a Linux environment where those resources are available. The tests are executable targets; the current CMake file does not register them with CTest.

## 14. Configuration and Limits

### Socket mode

- Uses IPv4 TCP. Use distinct display names because clients recognize their own messages by the name prefix.
- Chat text is limited to 1,000 UTF-8 bytes per line. Display names are limited to 31 UTF-8 bytes.
- The default port in `ConnectionConfig` is `8080`.
- The server bind address defaults to `0.0.0.0` in the shared configuration structure; the client address defaults to `127.0.0.1`.
- For connections between different computers, use the server machine's reachable LAN address and ensure the port is allowed by the host firewall.

### Shared-memory mode

- The [GUI](src/ui/SessionStore.cpp) generates both names from the room name, ignoring case and normalizing whitespace. Custom names must match on both sides.
- The CLI defaults to `/os_chat_shm` and `/os_chat_sem`. To join a GUI room, pass its names as `./build_shm/test_shm <shm-key> <semaphore-name>`.
- Maximum participants: 16.
- Retained ring-buffer records: 32.
- Maximum sender field: 31 text bytes plus null terminator.
- Maximum message text: 255 bytes plus null terminator.
- All participants must use compatible builds/layouts and run on the same Linux host.

The room keeps no durable message history. See [ring buffer and sequence numbers](#ring-buffer-and-sequence-numbers) for how the backend handles slow readers.

## 15. Troubleshooting

| Problem | Possible cause | What to check |
|---|---|---|
| `Qt6Widgets not found` | Qt 6 development package is missing | Install `qt6-base-dev` (Ubuntu/Debian) or the equivalent package for your distribution, then reconfigure. |
| `Address already in use` | Another process is listening on the selected TCP port | Stop the old server or choose another port. |
| Client cannot connect | Wrong IP/port, server not running, or firewall rule | Confirm the server is listening and that the client can reach the host and port. |
| Shared-memory room cannot be opened | Incorrect key, room does not exist, or stale/incompatible object | Check the exact key and whether the room should be created or joined; inspect the backend error. |
| Semaphore wait times out | The lock could not be acquired before the configured timeout | Check for a stuck or crashed process and stale IPC resources. The timeout avoids an indefinite wait but is not automatic owner-death recovery. |
| Room is full | All 16 SHM participant slots are occupied | Disconnect unused participants and retry. |
| Build uses stale generated files | Build directory contains configuration from different options | Run `make clean` and configure/build again. |

## 16. Scope and Limitations

This project focuses on IPC, networking, synchronization, threading, and GUI integration. It is not intended to be a production-secure messaging service.

Current scope excludes:

- User accounts, password-based login, or identity verification.
- TLS/encryption or end-to-end encryption.
- Persistent database-backed chat history.
- Private direct messages and file/media transfer.
- Native Windows or macOS builds.

TCP mode should only be used on trusted networks for this educational project. The application does not provide transport encryption or user authentication.

## 17. Further Documentation

- [`USER_STORIES.md`](docs/USER_STORIES.md) — agreed feature scope and acceptance criteria.
- [`SHM_GUI_INTEGRATION.md`](docs/SHM_GUI_INTEGRATION.md) — notes about integrating the shared-memory backend with the GUI.
- [Team handbook](docs/systemDevelopmentGuid.md) — background and development walkthrough.
- [`src/ui/UI_SPEC.md`](src/ui/UI_SPEC.md) — UI design and implementation notes.

---

## Contributors

See the [project contributors](https://github.com/Mahmoud12344/shm-socket-chat/graphs/contributors) for the commit history by author.
