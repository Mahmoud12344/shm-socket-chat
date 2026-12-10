# OS Chat: Beginner-Friendly Team Handbook

A Linux Operating Systems group project (5 teammates) building **two ways to chat** inside **one shared Qt6 window**:
1. **Sockets + Multithreading** (`src/socket/`) — chat between different computers (or terminals) over TCP.
2. **Shared Memory + Semaphores** (`src/shm/`) — chat between programs on the same Linux computer using shared RAM.

---

## Table of Contents

- [1. What We Are Building (Locked User Stories)](#1-what-we-are-building-locked-user-stories)
- [2. How the Project Works (In 30 Seconds)](#2-how-the-project-works-in-30-seconds)
- [3. Every Command Explained Simply](#3-every-command-explained-simply)
  - [3.1 Installing Dependencies (Linux)](#31-installing-dependencies-linux)
  - [3.2 Make Commands (Build and Run)](#32-make-commands-build-and-run)
  - [3.3 Git Commands (Team Workflow)](#33-git-commands-team-workflow)
- [4. Every File and Every Function Explained Simply](#4-every-file-and-every-function-explained-simply)
  - [4.1 Root Files](#41-root-files)
  - [4.2 Shared Contract (`include/IChatBackend.h`)](#42-shared-contract-includeichatbackendh)
  - [4.3 Socket Team Files (`src/socket/`)](#43-socket-team-files-srcsocket)
  - [4.4 Shared Memory Team Files (`src/shm/`)](#44-shared-memory-team-files-srcshm)
  - [4.5 UI Team Files (`src/ui/`)](#45-ui-team-files-srcui)
  - [4.6 Terminal Test Files (`cli_tests/`)](#46-terminal-test-files-cli_tests)
- [5. Step-by-Step Team Guides](#5-step-by-step-team-guides)
  - [5.1 Team 1: Socket Team Guide (2 Devs)](#51-team-1-socket-team-guide-2-devs)
  - [5.2 Team 2: Shared Memory Team Guide (2 Devs)](#52-team-2-shared-memory-team-guide-2-devs)
  - [5.3 Team 3: UI Team Guide (1 Dev)](#53-team-3-ui-team-guide-1-dev)
- [6. Final Integration and Troubleshooting](#6-final-integration-and-troubleshooting)
  - [6.1 Integration Checklist](#61-integration-checklist)
  - [6.2 Quick Troubleshooting Table](#62-quick-troubleshooting-table)

---

## 1. What We Are Building (Locked User Stories)

> **Goal (What you are trying to make/do):** Align all 5 teammates on the exact chat app we are building (one Qt6 GUI + Sockets backend + Shared Memory backend + Mock backend) and what we are skipping.
> **Simple Summary:** 10 locked user stories (`US-1`–`US-10`) split cleanly across the 3 teams.
> **Deliverable (Done when):** Everyone has read [USER_STORIES.md](USER_STORIES.md) and agrees on the locked scope before writing code.

Our project scope is **locked** in [USER_STORIES.md](USER_STORIES.md) so nobody has to guess what features to build. Here is the quick summary:

| ID | What the User Can Do | Who Builds It |
| --- | --- | --- |
| **US-1** | Pick `Mock`, `Sockets`, or `Shared Memory` and see only the fields for that mode | UI Team |
| **US-2** | Enter a username, click Connect/Disconnect, and see a clear red error on failure | UI Team |
| **US-3** | Send a message with Send or Enter and see `[HH:MM:SS] sender: text` | UI Team |
| **US-4** | See Online Users on the right and status text in the bottom bar | UI Team |
| **US-5** | Host a TCP chat room on a port so 2+ people can join | Socket Team |
| **US-6** | Join a host by IP + port and chat in real time with everyone connected | Socket Team |
| **US-7** | See join/leave notices and keep chatting even if one client quits abruptly | Socket Team |
| **US-8** | Create or join a local shared-memory room (`/os_chat_shm`, `/os_chat_sem`) | SHM Team |
| **US-9** | Exchange messages safely between 2+ local processes using a semaphore lock | SHM Team |
| **US-10** | Clean up `mmap`/semaphore handles and unlink `/dev/shm` when the last user leaves | SHM Team |

**What we are NOT building:** login/passwords, saved chat history or databases, private 1-on-1 DMs, file/image uploads, encryption, or Windows/macOS builds.

---

## 2. How the Project Works (In 30 Seconds)

> **Goal (What you are trying to make/do):** Understand how the UI and both backends plug into one shared interface (`include/IChatBackend.h`) so everyone works in parallel without breaking each other.
> **Simple Summary:** UI is the screen/remote, `IChatBackend.h` is the universal plug, and Mock / Sockets / Shared Memory are interchangeable cables.
> **Deliverable (Done when):** Every teammate can point to their own folder and explain how it connects to `IChatBackend.h`.

Think of the app like a **TV and a universal plug**:
- **`MainWindow` (`src/ui/`)** is the **TV screen and remote**. It shows buttons and chat messages, and does NOT care how messages travel.
- **`IChatBackend.h` (`include/`)** is the **universal plug**. All backends plug into it using the exact same 4 functions (`connectSession`, `sendMessage`, `disconnectSession`, `lastError`) and 3 callbacks (`onMessageReceived`, `onUsersUpdated`, `onTelemetryUpdated`).
- **`SocketBackend` (`src/socket/`)** is a **network cable**: sends text over Linux TCP sockets between machines.
- **`ShmBackend` (`src/shm/`)** is a **shared notebook with a bathroom key**: multiple programs on the same PC read/write the same chunk of RAM, taking turns using a semaphore ("key").
- **`MockBackend` (`src/ui/`)** is a **mirror**: repeats everything you type right back to you so the UI dev can test the screen without needing sockets or shared memory yet.

```text
  [ MainWindow (Qt6 Screen) ]
              |
     talks ONLY through
              v
  [ IChatBackend.h (Shared Plug) ]
     /        |         \
    v         v          v
[Mock]   [Sockets]   [Shared Memory]
(UI Dev) (2 Devs)       (2 Devs)
```

---

## 3. Every Command Explained Simply

> **Goal (What you are trying to make/do):** Get your Linux machine set up once, run your team's 1-word `make` command, and use Git branches cleanly.
> **Simple Summary:** Step-by-step explanation of dependency installs, every `make` shortcut (`socket-test`, `socket`, `shm`, `ui`, `all`, `run`, `clean`), and basic Git PR steps.
> **Deliverable (Done when):** Dependencies are installed, your team's `make` command runs with zero errors, and your personal Git branch is created.

### 3.1 Installing Dependencies (Linux)

> **Important for Socket and SHM teams:** You do **NOT** need Qt6 installed to compile and test your code with `make socket` or `make shm`. Only the UI dev (and full `make run` integration) needs Qt6.

Run the command for your Linux distro:

- **Ubuntu / Debian:**
  ```bash
  sudo apt update
  sudo apt install -y build-essential cmake
  # Add Qt6 (needed for `make ui` and `make run`):
  sudo apt install -y qt6-base-dev
  ```
  - `build-essential` installs `g++` (the C++ compiler) and `make`.
  - `cmake` reads `CMakeLists.txt` and generates the build files.
  - `qt6-base-dev` installs the Qt6 Widgets headers and CMake config files.

- **Fedora:**
  ```bash
  sudo dnf install -y gcc-c++ cmake make
  # Add Qt6 (needed for `make ui` and `make run`):
  sudo dnf install -y qt6-qtbase-devel
  ```
  - `gcc-c++` is the C++ compiler (`g++`).
  - `qt6-qtbase-devel` is Fedora's package for Qt6 headers and CMake support.

- **Arch Linux:**
  ```bash
  sudo pacman -S --needed base-devel cmake
  # Add Qt6 (needed for `make ui` and `make run`):
  sudo pacman -S --needed qt6-base
  ```

---

### 3.2 Make Commands (Build and Run)

Every command below is typed inside the `os-chat/` folder. Each team gets its own separate `build_<team>/` folder so nobody's compile errors can block another team.

1. **`make help`**
   - **What it does:** Prints the list of available `make` shortcuts without compiling anything.
   - **When to use it:** Anytime you forget the command names.

2. **`make socket`** (Socket Team)
   - **What it does:** Backward-compatible alias for `make socket-test`.

3. **`make socket-test`** (Socket Team server smoke test)
   - **What it does step by step:**
     1. Runs CMake with `BUILD_SOCKET=ON`, `BUILD_SHM=OFF`, `BUILD_UI=OFF` into `build_socket/`.
     2. Compiles only `src/socket/*.cpp` and `cli_tests/test_socket.cpp`.
     3. Starts the server, connects two local TCP clients, and verifies one broadcast line.
   - **Success output:** `PASS: SocketServer broadcast works on port <port>`.

4. **`make shm`** (Shared Memory Team)
   - **What it does step by step:**
     1. Runs CMake with `BUILD_SOCKET=OFF`, `BUILD_SHM=ON`, `BUILD_UI=OFF` into `build_shm/`.
     2. Compiles only `src/shm/*.cpp` and `cli_tests/test_shm.cpp` (links `rt` and `Threads`).
     3. Runs `./build_shm/test_shm` automatically.
   - **What you see right now (before implementation):** `ShmBackend connect failed: Shared memory backend not implemented yet`.

5. **`make ui`** (UI Team)
   - **What it does step by step:**
     1. Checks if `src/ui/main.cpp`, `MainWindow.h`, `MainWindow.cpp`, and `MainWindow.ui` exist yet.
     2. If they don't exist yet, prints a friendly reminder pointing to `src/ui/UI_SPEC.md` (and never breaks `make`).
     3. Once those 4 files exist, compiles only `src/ui/*` + Qt6 Widgets into `build_ui/` and launches `./build_ui/os_chat_gui`.

6. **`make all`** (Integrated Build)
   - **What it does:** Turns ON `BUILD_SOCKET`, `BUILD_SHM`, and `BUILD_UI` together into `build/` and compiles everything. If Qt6 isn't installed on the machine, it prints a notice and still builds `test_socket` and `test_shm`.

7. **`make run`** (Build Everything and Launch Full GUI)
   - **What it does:** Runs `make all` and then launches `./build/os_chat_gui` (the full app where `Mock`, `Sockets`, and `Shared Memory` are all linked in).

8. **`make clean`**
   - **What it does:** Runs `rm -rf build build_socket build_shm build_ui` to delete all compiled files so you can do a fresh build.

---

### 3.3 Git Commands (Team Workflow)

Never push directly to `main`. Each person works on their own branch:

1. **Create your own branch (once at the start):**
   ```bash
   git checkout main               # Switch to the main branch
   git pull origin main            # Download the latest team code
   git checkout -b my-feature-name # Create and switch to your own branch
   ```
   Suggested branch names: `sockets-server`, `sockets-client`, `shm-sync`, `shm-backend`, `ui-design`.

2. **Check what you changed and save a commit:**
   ```bash
   git status                      # Shows which files you edited (red = unsaved)
   git add src/your_folder/        # Stages ONLY your team's folder for saving
   git commit -m "Short message"   # Saves a snapshot with a clear description
   git push -u origin my-feature-name # Uploads your branch to GitHub/GitLab
   ```

3. **Merge into `main`:**
   - Open a **Pull Request** on GitHub/GitLab from your branch into `main`.
   - Ask 1 teammate to check it, and confirm `make all` compiles cleanly before merging.

---

## 4. Every File and Every Function Explained Simply

> **Goal (What you are trying to make/do):** Know the exact job of every file, struct, and function in the skeleton before editing anything.
> **Simple Summary:** Plain-English Input -> Job -> Output dictionary for all files across root, `include/`, `src/`, and `cli_tests/`.
> **Deliverable (Done when):** You know every function you need to implement in your folder and never edit another team's files by mistake.

### 4.1 Root Files

- **`CMakeLists.txt`** — Tells CMake how to compile the project using C++17 and `-Wall -Wextra` warnings. Has 3 switches (`BUILD_SOCKET`, `BUILD_SHM`, `BUILD_UI`) so each team can compile only its own targets (`socket_backend` + `test_socket`, `shm_backend` + `test_shm`, or `os_chat_gui`).
- **`Makefile`** — Short wrapper around `cmake` so you only have to type `make socket`, `make shm`, `make ui`, `make all`, `make run`, or `make clean`.
- **`.gitignore`** — Tells Git to ignore `build*/` folders, IDE settings (`.vscode/`, `.idea/`), and compiled `.o`/`.a` files so we never upload temporary build artifacts.
- **`USER_STORIES.md`** — Lists the 10 locked user stories (`US-1` to `US-10`) and what is out of scope.

---

### 4.2 Shared Contract (`include/IChatBackend.h`)

This file is **frozen on Day 1** — everyone reads it, and nobody edits it without team agreement.

- **`struct ConnectionConfig`** — A bag of settings filled by the UI (or CLI test) and passed into `connectSession()`:
  - `username`: display name of the person connecting.
  - `isHost`, `ip`, `port`: used only by Socket mode (`true` = start server, `false` = join `ip:port`).
  - `shmKey`, `semName`, `bufferSize`, `createIfMissing`: used only by Shared Memory mode.
- **`struct ChatMessage`** — One message shown in the chat box:
  - `sender` (who sent it), `text` (what they wrote), `timestamp` (`"HH:MM:SS"`), `isSystem` (`true` for system notices like join/leave, `false` for normal chat).
- **`class IChatBackend`** — Abstract base class with 4 functions and 3 callbacks:
  - `virtual ~IChatBackend() = default;` — ensures deleting a backend through an `IChatBackend*` pointer cleans up the derived class properly.
  - `connectSession(config)` — **Input:** `ConnectionConfig`. **Job:** start or join the chat room. **Output:** `true` if connected, `false` if failed (and saves reason for `lastError()`).
  - `sendMessage(text)` — **Input:** message string. **Job:** send the message to everyone in the room.
  - `disconnectSession()` — **Job:** stop background threads and close sockets/shared memory cleanly. Safe to call even if not connected.
  - `lastError()` — **Output:** plain-English error text explaining why `connectSession()` returned `false`.
  - `onMessageReceived` — callback function invoked whenever a message arrives.
  - `onUsersUpdated` — callback function invoked whenever the online users list changes.
  - `onTelemetryUpdated` — callback function invoked to show short status text in the bottom bar.

---

### 4.3 Socket Team Files (`src/socket/`)

#### `SocketServer.h` / `SocketServer.cpp` (Sockets Dev 1)
Handles the host side (accepting multiple clients and forwarding messages to all of them).
- `start(int port)` — **Input:** TCP port (e.g. `8080`). **Job:** create a TCP listening socket, bind to `port`, start listening, and launch an accept thread. **Output:** `true` on success, `false` on failure (sets `lastError_`).
- `broadcast(const std::string& line)` — **Input:** one formatted message line. **Job:** lock the client list with a mutex and `send()` the line to every connected client socket.
- `stop()` — **Job:** stop accepting clients, close all client and server sockets so threads unblock, and `join()` all threads.
- `lastError()` — **Output:** why `start()` failed.

#### `SocketClient.h` / `SocketClient.cpp` (Sockets Dev 2)
Handles one client connection (connecting to a host, sending lines, and reading incoming lines).
- `connectTo(ip, port, username)` — **Input:** host IP, port, username. **Job:** open TCP socket, `connect()`, send username handshake, and start a background reader thread that calls `onLineReceived` for each incoming `'\n'` line. **Output:** `true` on success, `false` on failure.
- `sendLine(const std::string& line)` — **Input:** one message line. **Job:** send it over the TCP socket.
- `disconnect()` — **Job:** `shutdown()` + `close()` the socket and `join()` the reader thread.
- `lastError()` — **Output:** why `connectTo()` failed.

#### `SocketBackend.h` / `SocketBackend.cpp` (Socket Team Together)
Connects `SocketServer` + `SocketClient` to the shared `IChatBackend` interface.
- `connectSession(config)` — **Job:** if `config.isHost`, call `server_.start(config.port)` and connect `client_` to `127.0.0.1`; otherwise connect `client_` to `config.ip:config.port`. Wire `client_.onLineReceived` to turn each received line into a `ChatMessage` (with local timestamp) and call `onMessageReceived`.
- `sendMessage(text)` — **Job:** format `username` + `text` into one wire line and pass to `client_.sendLine()`.
- `disconnectSession()` — **Job:** calls `client_.disconnect()` then `server_.stop()`.
- `lastError()` — **Output:** why `connectSession()` failed.

---

### 4.4 Shared Memory Team Files (`src/shm/`)

#### `ShmLayout.h` (SHM Team Together)
Header-only structs placed directly inside shared RAM (`mmap`) so two processes see the exact same bytes:
- `kShmMaxMessages = 32`, `kShmMaxSender = 32`, `kShmMaxText = 256` — fixed buffer sizes.
- `struct ShmMessageSlot` — one message box (`seq`, `char sender[32]`, `char text[256]`, `isSystem`).
- `struct ShmRingBuffer` — the shared notebook (`writeSeq` counter, `activeUsers` count, and `slots[32]` array).

#### `ShmSync.h` / `ShmSync.cpp` (SHM Dev 1)
Simple wrapper around a Linux POSIX named semaphore (`sem_t*`) so only one process writes/reads at a time.
- `open(semName, create)` — **Input:** semaphore name starting with `/` (e.g. `"/os_chat_sem"`), and whether to create it (`O_CREAT`). **Job:** open the semaphore with initial value `1`. **Output:** `true` on success, `false` on failure.
- `lock()` — **Job:** call `sem_wait()` (wait until nobody else holds the key, then take it).
- `unlock()` — **Job:** call `sem_post()` (give the key back so other processes can go).
- `close(unlinkName)` — **Job:** call `sem_close()`, and if `unlinkName` is `true`, call `sem_unlink()` to delete the semaphore from `/dev/shm`.
- `lastError()` — **Output:** why `open()` failed.

#### `ShmBackend.h` / `ShmBackend.cpp` (SHM Dev 2)
Connects POSIX shared memory + `ShmSync` to the shared `IChatBackend` interface.
- `connectSession(config)` — **Job:** open/create shared memory with `shm_open()`, size it with `ftruncate()`, map it into `ring_` with `mmap()`, open `sync_`, and start a background reader thread watching `ring_->writeSeq` for new messages.
- `sendMessage(text)` — **Job:** `sync_.lock()`, copy `username` and `text` into `ring_->slots[nextSeq % 32]`, bump `ring_->writeSeq`, `sync_.unlock()`.
- `disconnectSession()` — **Job:** stop and `join()` the reader thread, decrement `activeUsers`, `munmap(ring_)`, `close()` the fd, and unlink shared memory + semaphore if you are the last user leaving.
- `lastError()` — **Output:** why `connectSession()` failed.

---

### 4.5 UI Team Files (`src/ui/`)

#### Provided Starter Files
- **`src/ui/UI_SPEC.md`** — Visual wireframes (dots & dashes drawings), exact filenames to create, widget `objectName`s, and copy-ready `Qt::QueuedConnection` wiring rules.
- **`src/ui/MockBackend.h`** — Header-only fake backend for testing the GUI alone (`connectSession`, `sendMessage`, `disconnectSession`, `lastError`, `nowHHMMSS`).

#### Files the UI Dev Creates (following `src/ui/UI_SPEC.md`)
- **`main.cpp`** — Creates `QApplication`, creates `MainWindow`, calls `show()`, runs `app.exec()`.
- **`MainWindow.ui`** — Qt Designer XML layout file for the window.
- **`MainWindow.h` / `MainWindow.cpp`** — Window logic talking only to `IChatBackend*` via `Qt::QueuedConnection` signals/slots.

---

### 4.6 Terminal Test Files (`cli_tests/`)

- **`cli_tests/test_socket.cpp`** — Minimal `main()` that creates a `SocketBackend`, prints incoming messages with `std::cout`, calls `connectSession(config)`, and loops reading lines from `std::cin` to `sendMessage()` until you type `/quit`.
- **`cli_tests/test_shm.cpp`** — Minimal `main()` that does the exact same thing for `ShmBackend`.

---

## 5. Step-by-Step Team Guides

> **Goal (What you are trying to make/do):** Give each of the 3 sub-teams an independent, step-by-step playbook to finish their own part.
> **Simple Summary:** Jump straight to your team's subsection (`5.1`, `5.2`, or `5.3`) for your exact files, APIs, pitfalls, and reference docs.
> **Deliverable (Done when):** Each team delivers a working, tested Pull Request into `main` covering its assigned user stories.

### 5.1 Team 1: Socket Team Guide (2 Devs)

> **Goal (What you are trying to make/do):** Build a multi-client TCP chat backend (`SocketServer`, `SocketClient`, `SocketBackend`) that works across multiple machines on the same LAN (or multiple terminals on one PC).
> **Simple Summary:** Dev 1 builds the host server (`socket/bind/listen/accept` + mutex-protected broadcast); Dev 2 builds the client (`connect` + reader thread); together you wire `SocketBackend` and test via `make socket`.
> **Deliverable (Done when):** Working `src/socket/*` passing `US-5`, `US-6`, and `US-7` (2+ terminals/laptops chatting in real time, join/leave notices, clean disconnect with no crashes or hung threads), merged via PR.

**Work Plan & Deliverables Checklist:**

- **Milestone 1 — Sockets Dev 1 (`src/socket/SocketServer.h/.cpp`):**
  - [ ] Open TCP socket, enable `SO_REUSEADDR`, `bind(INADDR_ANY, port)`, and `listen()`.
  - [ ] Run a background accept `std::thread` that spawns one `std::thread` per connected client.
  - [ ] Protect the client socket list with a `std::mutex` and implement `broadcast(line)` to send to every client.
  - [ ] Implement clean `stop()` (`shutdown(SHUT_RDWR)` + `close()` on all sockets, then `join()` all threads).
- **Milestone 2 — Sockets Dev 2 (`src/socket/SocketClient.h/.cpp`):**
  - [ ] Connect to `ip:port` via `inet_pton()` + `connect()` and send the username handshake.
  - [ ] Run a background reader `std::thread` that buffers `recv()` bytes until `'\n'` and invokes `onLineReceived`.
  - [ ] Implement `sendLine(line)` and clean `disconnect()` (`shutdown()` + `close()` + `join()`).
- **Milestone 3 — Both Together (`src/socket/SocketBackend.h/.cpp` + `cli_tests/test_socket.cpp`):**
  - [ ] In `connectSession(config)`: if `isHost`, start `server_` then connect `client_` to `127.0.0.1`; otherwise connect `client_` to `config.ip:config.port`.
  - [ ] Parse incoming lines, stamp `[HH:MM:SS]` on receive, and call `onMessageReceived`, `onUsersUpdated`, and `onTelemetryUpdated` (including join/leave system notices).
  - [ ] Add a `client` flag in `cli_tests/test_socket.cpp` so two terminals can chat as Host + Client.
- **Final Deliverables (PR to `main`):**
  1. `make socket` compiles with zero compiler warnings.
  2. 2 terminals on one PC AND 2 laptops on the same LAN chat live (`US-5`, `US-6`).
  3. Killing one client (`Ctrl+C`) posts a leave notice and never crashes the host or remaining clients (`US-7`).

**Analogy:** `SocketServer` is a **restaurant receptionist** answering incoming phone calls and repeating every order over the intercom. `SocketClient` is **your phone** dialing the receptionist and listening for announcements.

**Who edits what:**
- **Dev 1:** `src/socket/SocketServer.h` + `src/socket/SocketServer.cpp`
- **Dev 2:** `src/socket/SocketClient.h` + `src/socket/SocketClient.cpp`
- **Both:** `src/socket/SocketBackend.h/.cpp` + `cli_tests/test_socket.cpp`

**What APIs to use:**
- **Linux kernel syscalls** for sockets: `<sys/socket.h>`, `<netinet/in.h>`, `<arpa/inet.h>`, `<unistd.h>` (`socket`, `setsockopt`, `bind`, `listen`, `accept`, `inet_pton`, `connect`, `send`, `recv`, `shutdown`, `close`).
- **C++17 standard library** for threads/locks: `<thread>`, `<mutex>`, `<atomic>` (`std::thread`, `std::mutex`, `std::lock_guard`, `std::atomic<bool>`).

**Dead-simple build & test loop:**
1. Run `make socket` — compiles only your code and runs `./build_socket/test_socket`.
2. To test two users talking in two terminals: update `cli_tests/test_socket.cpp` so running `./build_socket/test_socket` acts as Host and `./build_socket/test_socket client` acts as Client, then run both side by side!

**Top 4 beginner mistakes to avoid:**
1. Always end each sent wire message with `'\n'` and buffer `recv()` bytes until you see `'\n'` (TCP can split or merge chunks).
2. Always call `setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, ...)` before `bind()` so restarting the server doesn't fail with `Address already in use`.
3. Always lock your `std::mutex` before adding, removing, or looping over the client socket list.
4. On disconnect/stop, call `shutdown(fd, SHUT_RDWR)` and `close(fd)` **before** calling `thread.join()`, otherwise `recv()`/`accept()` blocks forever.

**Helpful Linux `man` Pages (run these in your terminal):**
> **Tip for beginners:** Section `2` = Linux kernel syscalls, `3` = C library functions, `7` = big-picture overviews. Inside `man`, press `/` to search and `q` to quit. (If any page is missing, install `manpages-dev` on Ubuntu/Debian or `man-pages` on Fedora.)

| Command to Run | What It Explains |
| --- | --- |
| `man 7 ip` | Overview of IPv4 `sockaddr_in`, `INADDR_ANY`, and ports |
| `man 2 socket` | Creating a TCP socket (`AF_INET`, `SOCK_STREAM`) |
| `man 2 setsockopt` | Setting `SO_REUSEADDR` so quick restarts don't fail |
| `man 2 bind` / `man 2 listen` / `man 2 accept` | Host server steps to wait for and accept clients |
| `man 3 inet_pton` / `man 2 connect` | Converting `"127.0.0.1"` and connecting as a client |
| `man 2 send` / `man 2 recv` | Sending and reading raw bytes over a socket |
| `man 2 shutdown` / `man 2 close` | Waking blocked `recv()`/`accept()` calls and closing fds |
| `man 7 pthreads` | Background on Linux threads (`std::thread` wraps these) |

---

### 5.2 Team 2: Shared Memory Team Guide (2 Devs)

> **Goal (What you are trying to make/do):** Build a local same-machine IPC chat backend (`ShmSync`, `ShmBackend`, `ShmLayout.h`) using POSIX shared RAM and a named semaphore lock.
> **Simple Summary:** Dev 1 builds the semaphore lock wrapper (`sem_open/sem_wait/sem_post`); Dev 2 maps `ShmRingBuffer` (`shm_open/ftruncate/mmap`) with a reader thread; together you test 2 local terminals via `make shm`.
> **Deliverable (Done when):** Working `src/shm/*` passing `US-8`, `US-9`, and `US-10` (2+ local processes chatting safely with zero garbled text and clean `/dev/shm` cleanup when the last user leaves), merged via PR.

**Work Plan & Deliverables Checklist:**

- **Milestone 1 — SHM Dev 1 (`src/shm/ShmSync.h/.cpp`):**
  - [ ] Implement `open(semName, create)` using `sem_open()` (initial value `1`, capture `strerror(errno)` into `lastError_` on `SEM_FAILED`).
  - [ ] Implement `lock()` (`sem_wait`, retrying on `EINTR`) and `unlock()` (`sem_post`).
  - [ ] Implement `close(unlinkName)` (`sem_close()`, plus `sem_unlink()` when `unlinkName` is `true`).
- **Milestone 2 — SHM Dev 2 (`src/shm/ShmBackend.h/.cpp` + `src/shm/ShmLayout.h`):**
  - [ ] In `connectSession(config)`: call `shm_open()`, `ftruncate(sizeof(ShmRingBuffer))` when creating, `mmap()` into `ring_`, and open `sync_`.
  - [ ] Increment `ring_->activeUsers` under lock and launch a background reader `std::thread` checking `ring_->writeSeq > lastSeenSeq_`.
  - [ ] In `sendMessage(text)`: lock `sync_`, write `sender` + `text` into `slots[nextSeq % 32]` with explicit `'\0'` null-termination, increment `writeSeq`, unlock `sync_`.
  - [ ] In reader thread & `disconnectSession()`: stamp `[HH:MM:SS]` on receive, fire `onMessageReceived`/`onUsersUpdated`/`onTelemetryUpdated`, join thread, `munmap`/`close`, and unlink `/dev/shm` when the last user leaves.
- **Final Deliverables (PR to `main`):**
  1. `make shm` compiles with zero compiler warnings.
  2. 2+ local terminals running `./build_shm/test_shm` exchange rapid messages with zero garbled text or deadlocks (`US-8`, `US-9`).
  3. After all users disconnect, `ls /dev/shm` shows zero leftover `os_chat_*` files (`US-10`).

**Analogy:** `ShmRingBuffer` (`ShmLayout.h`) is a **shared whiteboard with 32 numbered slots** in RAM. `ShmSync` is the **single marker pen**: whoever holds the marker writes or reads, then puts the marker back so no two processes scribble on top of each other.

**Who edits what:**
- **Dev 1:** `src/shm/ShmSync.h` + `src/shm/ShmSync.cpp`
- **Dev 2:** `src/shm/ShmBackend.h` + `src/shm/ShmBackend.cpp`
- **Both:** `src/shm/ShmLayout.h` + `cli_tests/test_shm.cpp`

**Why `ShmLayout.h` uses `char[]` and `writeSeq % 32`:**
- Never put `std::string` or `std::vector` inside shared memory — they store memory pointers that crash other processes. `char[32]` and `char[256]` put raw text bytes directly inside the shared block.
- Each new message increments `writeSeq` (`1, 2, 3...`) and lands in `slots[nextSeq % 32]`. Each process remembers `lastSeenSeq_` locally and reads every slot from `lastSeenSeq_ + 1` up to `writeSeq`.

**What APIs to use:**
- **POSIX shared memory & semaphores:** `<fcntl.h>`, `<sys/mman.h>`, `<semaphore.h>`, `<unistd.h>` (`shm_open`, `ftruncate`, `mmap`, `munmap`, `shm_unlink`, `sem_open`, `sem_wait`, `sem_post`, `sem_close`, `sem_unlink`).
- **C++17 standard library** for the reader thread: `<thread>`, `<atomic>`, `<chrono>`, `<cstring>`.

**Dead-simple build & test loop:**
1. Run `make shm` — compiles only your code and runs `./build_shm/test_shm`.
2. Open **two terminals** on the same machine and run `./build_shm/test_shm` in both to chat between processes!

**Top 4 beginner mistakes to avoid:**
1. `shmKey` and `semName` **must start with `/`** (like `"/os_chat_shm"` and `"/os_chat_sem"`).
2. Always call `ftruncate(fd, sizeof(ShmRingBuffer))` before `mmap()` when creating shared memory — mapping a 0-byte file crashes with `SIGBUS`.
3. Always put `'\0'` at the end of `sender` and `text` after `strncpy` so strings never overrun.
4. If `Ctrl+C` leaves a locked semaphore behind, delete the stale files in `/dev/shm/`:
   ```bash
   ls -la /dev/shm
   rm -f /dev/shm/os_chat_* /dev/shm/sem.os_chat_*
   ```

**Helpful Linux `man` Pages (run these in your terminal):**

| Command to Run | What It Explains |
| --- | --- |
| `man 7 shm_overview` | Best starting overview + example of POSIX shared memory |
| `man 3 shm_open` / `man 3 shm_unlink` | Opening/creating and deleting `/dev/shm` memory objects |
| `man 2 ftruncate` | Setting the byte size of the shared memory object before `mmap` |
| `man 2 mmap` / `man 2 munmap` | Mapping shared memory into `ShmRingBuffer*` and unmapping it |
| `man 7 sem_overview` | Best starting overview of POSIX named semaphores |
| `man 3 sem_open` | Creating or opening a named semaphore (`O_CREAT`, initial value `1`) |
| `man 3 sem_wait` / `man 3 sem_post` | Locking (`lock()`) and unlocking (`unlock()`) the semaphore |
| `man 3 sem_close` / `man 3 sem_unlink` | Closing this process's handle and removing the global semaphore |

---

### 5.3 Team 3: UI Team Guide (1 Dev)

> **Goal (What you are trying to make/do):** Build a clean, responsive, thread-safe Qt6 Widgets GUI (`main.cpp`, `MainWindow.h`, `MainWindow.cpp`, `MainWindow.ui`) that talks ONLY to `IChatBackend*`.
> **Simple Summary:** Follow the wireframes in `src/ui/UI_SPEC.md`, test standalone with `MockBackend.h` using `make ui`, route background callbacks through `Qt::QueuedConnection`, and polish the UX.
> **Deliverable (Done when):** Those 4 files inside `src/ui/` passing `US-1`–`US-4` via `make ui` (plus input validation, clean styling, and final `make run` QA screenshots), merged via PR.

**Work Plan & Deliverables Checklist:**

- **Milestone 1 — Core Window (`src/ui/UI_SPEC.md`):**
  - [ ] Create the exact 4 files: `src/ui/main.cpp`, `src/ui/MainWindow.h`, `src/ui/MainWindow.cpp`, `src/ui/MainWindow.ui`.
  - [ ] Show/hide `socketsPanel` and `shmPanel` based on `modeCombo` (`US-1`).
  - [ ] Implement Connect/Disconnect toggle + red `lastError()` display on failure (`US-2`).
  - [ ] Wire `Send` button + `Enter` key (`returnPressed`) to send messages and display `[HH:MM:SS] sender: text` (`US-3`), plus `Online Users` and bottom status-bar telemetry (`US-4`).
- **Milestone 2 — Thread Safety & Standalone Build:**
  - [ ] Route all 3 `IChatBackend` callbacks through Qt signals connected with `Qt::QueuedConnection`.
  - [ ] Guard `SocketBackend.h` / `ShmBackend.h` with `#ifdef HAS_SOCKET_BACKEND` / `#ifdef HAS_SHM_BACKEND` so `make ui` compiles standalone.
  - [ ] Disconnect and reset `backend_` inside `~MainWindow()`.
- **Milestone 3 — Polish & Integration QA:**
  - [ ] Add QSS theme styling, draggable `QSplitter`, word wrap on `messagesList`, and distinct colors for system/own/peer messages.
  - [ ] Disable `ipEdit` when `Host` is checked, validate leading `/` in SHM inputs, add `Create if missing` checkbox + `Clear Chat` button + `Online Users (N)` count.
  - [ ] Test a background reply thread in `MockBackend.h`, then run `make run` with both real backends and capture demo screenshots.
- **Final Deliverables (PR to `main`):**
  1. `make ui` compiles with zero warnings and passes `US-1`–`US-4` standalone.
  2. `make run` integrates smoothly with Sockets + Shared Memory with zero UI freezes or crashes.

**Analogy:** `MainWindow` is the **TV screen and remote** — it only presses buttons on `IChatBackend*` and shows whatever comes back. `MockBackend.h` is a **mirror** so you can build and test the whole screen on your own from Day 1.

**Your starter files:**
- `src/ui/UI_SPEC.md` — your complete blueprint (dots-and-dashes wireframes, widget `objectName`s, and copy-ready wiring code).
- `src/ui/MockBackend.h` — fake local backend so you don't have to wait for Socket or SHM teams.

**Exact 4 files you must create** (so `CMakeLists.txt` and `make ui` automatically find and build them):
- `src/ui/main.cpp`
- `src/ui/MainWindow.h`
- `src/ui/MainWindow.cpp`
- `src/ui/MainWindow.ui`

**How to create & open your UI in Qt Creator (step by step):**
1. Install Qt6 dev packages (Section 3.1) and Qt Creator (`sudo dnf install -y qt-creator` on Fedora, or `sudo apt install -y qtcreator` on Ubuntu/Debian).
2. In Qt Creator:
   - Use **File -> New File -> Qt -> Qt Designer Form Class -> Main Window**, name the class `MainWindow`, and save it inside `src/ui/` (creates `MainWindow.h`, `MainWindow.cpp`, `MainWindow.ui`), then add `src/ui/main.cpp`.
   - To open the project in Qt Creator later, open the **root `CMakeLists.txt`** (not `src/ui/`), or open the `.ui` file directly with `qtcreator src/ui/MainWindow.ui`.
3. Draw the layout from [src/ui/UI_SPEC.md](src/ui/UI_SPEC.md) (top Mode/Username/Connect bar, Sockets panel, SHM panel, error label, Messages + Online Users lists, bottom Send bar, status bar).

**Dead-simple build & test loop:**
1. Run `make ui` — compiles ONLY `src/ui/` with `MockBackend` and launches `./build_ui/os_chat_gui`.
2. Verify all 4 UI user stories (`US-1` to `US-4` in `USER_STORIES.md`):
   - Switching `modeCombo` shows only the matching fields (`Mock`, `Sockets`, `Shared Memory`).
   - Empty username (or clicking Connect on an unincluded backend) shows a red error in `statusLabel` without crashing.
   - Sending via `Send` or `Enter` displays `[HH:MM:SS] sender: text`.
   - Connecting/disconnecting updates `Online Users` and the bottom status bar telemetry.

**What to build next (once the basics work):**
- **Visual polish:** add a clean Qt Stylesheet (QSS), replace the fixed chat row with a draggable `QSplitter`, enable word wrap on `messagesList`, and style system messages vs. your own messages vs. peers' messages differently.
- **Smart validation:** disable `ipEdit` when `Host` is checked; show a friendly error if `shmKey` or `semName` doesn't start with `/`; add a `Create if missing` checkbox for SHM (`config.createIfMissing`); add a `Clear Chat` button and `Online Users (N)` count.
- **Stress-test threading:** add a small `std::thread` inside `MockBackend.h` (e.g., a simulated bot replying every 2 seconds) to prove `Qt::QueuedConnection` never freezes or crashes the window.
- **Integration & QA:** once Socket and SHM teams merge, run `make run` to test all 3 modes end-to-end and take demo screenshots.

**Top 4 beginner Qt mistakes to avoid:**
1. **Touching Qt widgets from a worker thread:** never edit `ui_->...` directly inside `onMessageReceived`, `onUsersUpdated`, or `onTelemetryUpdated`. Always `emit` a Qt signal connected with `Qt::QueuedConnection`.
2. **Breaking standalone `make ui`:** always wrap `#include "SocketBackend.h"` and `#include "ShmBackend.h"` inside `#ifdef HAS_SOCKET_BACKEND` / `#ifdef HAS_SHM_BACKEND` (exact snippet in `src/ui/UI_SPEC.md`).
3. **Setting callbacks too late:** always assign `onMessageReceived`, `onUsersUpdated`, and `onTelemetryUpdated` **before** calling `backend_->connectSession(config)`.
4. **Skipping cleanup on exit:** always call `backend_->disconnectSession()` inside `~MainWindow()` so background threads stop cleanly before the window closes.

**Helpful Qt6 References (search in Qt Creator's Help tab or doc.qt.io):**

| Qt6 Class / Topic | What You Use It For |
| --- | --- |
| `QMainWindow` + `QStatusBar` | Main window frame and bottom telemetry bar |
| `QComboBox`, `QLineEdit`, `QSpinBox`, `QCheckBox` | Mode dropdown, text/IP/key inputs, port selector, Host toggle |
| `QListWidget`, `QSplitter` | Message feed, online users list, and resizable split pane |
| `Qt::QueuedConnection` (Signals & Slots) | Safely forwarding background-thread backend callbacks to the UI thread |
| Qt Style Sheets (QSS) | CSS-like styling for colors, rounded buttons, and dark/light theme |
| Qt Designer Manual | Drag-and-drop editing of `src/ui/MainWindow.ui` |

---

## 6. Final Integration and Troubleshooting

> **Goal (What you are trying to make/do):** Combine all 3 teams' merged code into one working `./build/os_chat_gui` executable ready for your class demo.
> **Simple Summary:** Pull `main`, run `make clean && make run`, test all 3 modes live, and use the troubleshooting table if anything pops up.
> **Deliverable (Done when):** One verified integrated build where Mock, Sockets (2+ windows / LAN), and Shared Memory (2+ local windows) all work smoothly with zero crashes.

### 6.1 Integration Checklist

When all 3 teams have merged their Pull Requests into `main`:
1. `git checkout main && git pull origin main`
2. `make clean && make run`
3. Test all 3 modes in the GUI:
   - **Mock:** connect, send a message, verify echo + user list + status bar + disconnect.
   - **Sockets:** open two `./build/os_chat_gui` windows — one as Host (`127.0.0.1:8080`), one as Client — and chat both ways.
   - **Shared Memory:** open two `./build/os_chat_gui` windows on the same PC, connect both to `/os_chat_shm` + `/os_chat_sem`, and chat both ways.

---

### 6.2 Quick Troubleshooting Table

| Problem | Why It Happened | How to Fix It |
| --- | --- | --- |
| `Qt6Widgets not found` when running `make ui` or `make run` | Qt6 dev package isn't installed | Install `qt6-qtbase-devel` (Fedora) or `qt6-base-dev` (Ubuntu/Debian), then re-run |
| Socket host says `Address already in use` | Previous run's port is still held briefly by Linux | Enable `SO_REUSEADDR` before `bind()`, wait ~30s, or pick another port (e.g. `8081`) |
| SHM crashes with `SIGBUS` (`Bus error`) | `mmap()` was called on a 0-byte shared memory file | Call `ftruncate(fd, sizeof(ShmRingBuffer))` before `mmap()` |
| SHM freezes on `connectSession()` or `sendMessage()` | A crashed run left the semaphore locked in `/dev/shm` | Run `rm -f /dev/shm/os_chat_* /dev/shm/sem.os_chat_*` |
| GUI crashes when a background message arrives | Code touched a Qt widget directly inside a backend callback | Never touch `ui_->...` inside callbacks; only `emit` the `Qt::QueuedConnection` signals |
| CMake errors after moving/renaming files | Old build cache in `build*/` | Run `make clean` and run your `make` command again |
