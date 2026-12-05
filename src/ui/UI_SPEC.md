# UI Blueprint & Specification (`src/ui/`)

> **Owner:** UI Dev (1 developer)
> **Purpose:** Everything you need to design, build, and test the Qt6 Widgets chat GUI from scratch — without guessing file names, layouts, or how to connect to the backend teams.

---

## 1. Exact Files to Create (So `make` Automatically Picks Them Up)

Right now, `src/ui/` only contains:
- `src/ui/UI_SPEC.md` (this blueprint)
- `src/ui/MockBackend.h` (fake local echo backend so you can test immediately)

To make `make ui` and `make run` compile automatically **without editing `CMakeLists.txt` or `Makefile`**, create these **exact 4 files** inside `src/ui/`:

```text
src/ui/
├── UI_SPEC.md        # (already here) This blueprint
├── MockBackend.h     # (already here) Fake echo backend for standalone testing
├── main.cpp          # CREATE THIS: QApplication + MainWindow().show()
├── MainWindow.h      # CREATE THIS: MainWindow class + signals/slots
├── MainWindow.cpp    # CREATE THIS: Button handlers + IChatBackend wiring
└── MainWindow.ui     # CREATE THIS: Qt Designer visual layout XML
```

> Until all 4 files exist, `make ui` and `make all` will skip `os_chat_gui` cleanly and never break anyone else's build. As soon as all 4 files exist, CMake automatically builds `os_chat_gui`!

---

## 2. What to Draw (Wireframes with Dots & Dashes)

### 2.1 Main Window Layout (`Mode = Mock` / Default)

```text
+-----------------------------------------------------------------------------+
| OS Chat                                                               [_][X]|
+-----------------------------------------------------------------------------+
| Mode: [ Mock v ]   Username: [ user1            ]   [ Connect ]             |
|-----------------------------------------------------------------------------|
| (Optional extra settings row appears ONLY for Sockets or Shared Memory)     |
|-----------------------------------------------------------------------------|
| [ Status / Red Error Message Label ]                                        |
|-----------------------------------------------------------------------------|
| Messages                                    | Online Users                  |
| +-----------------------------------------+ | +---------------------------+ |
| | [12:01:02] * Connected to MockBackend   | | | user1                     | |
| | [12:01:05] user1: hello world           | | |                           | |
| |                                         | | |                           | |
| |                                         | | |                           | |
| +-----------------------------------------+ | +---------------------------+ |
|-----------------------------------------------------------------------------|
| [ Type a message and press Enter...                              ] [ Send ] |
+-----------------------------------------------------------------------------+
|                                                  Status bar: Idle / Metrics |
+-----------------------------------------------------------------------------+
```

### 2.2 Extra Row When `Mode = Sockets` (Index 1)

Hide this row for `Mock` and `Shared Memory`; show it **only** when `Mode == Sockets`:

```text
| [ ] Host     IP: [ 127.0.0.1        ]     Port: [ 8080  ^v ]                |
```
- Tip: When `[x] Host` is checked, you can disable the `IP` box (since a host listens on the local machine).

### 2.3 Extra Row When `Mode = Shared Memory` (Index 2)

Hide this row for `Mock` and `Sockets`; show it **only** when `Mode == Shared Memory`:

```text
| SHM Key: [ /os_chat_shm    ]   Semaphore: [ /os_chat_sem    ]   [x] Create  |
```
- `[x] Create` maps to `config.createIfMissing` (`true` by default so the first person creates `/os_chat_shm`, and others can uncheck or leave checked).

### 2.4 Connected vs. Failed-Connect States

**When `connectSession()` returns `true`:**
- `Connect` button text changes to **`Disconnect`**.
- `Mode`, `Username`, `socketsPanel`, and `shmPanel` are **disabled** (locked) until disconnecting.
- `messageInput` and `sendButton` become **enabled**, and cursor focuses `messageInput`.
- `statusLabel` shows **`Connected`** (green).

**When `connectSession()` returns `false`:**
- Stay disconnected (inputs stay unlocked, `messageInput` stays disabled).
- `statusLabel` displays **`backend_->lastError()`** in red (for example: `"Sockets backend not implemented yet"` or `"Username cannot be empty"`). **Never crash!**

---

## 3. Recommended Widgets & `objectName` Table

If you draw `MainWindow.ui` in **Qt Creator / Qt Designer**, use these widgets and `objectName`s:

| Widget Purpose | Qt Class | Recommended `objectName` | Default Value / Range |
| --- | --- | --- | --- |
| Mode dropdown | `QComboBox` | `modeCombo` | Items: `Mock`, `Sockets`, `Shared Memory` |
| Username box | `QLineEdit` | `usernameEdit` | `"user1"` |
| Connect toggle | `QPushButton` | `connectButton` | `"Connect"` |
| Sockets container | `QWidget` | `socketsPanel` | Contains `hostCheckBox`, `ipEdit`, `portSpinBox` |
| Host toggle | `QCheckBox` | `hostCheckBox` | Unchecked (`false`) |
| Server IP box | `QLineEdit` | `ipEdit` | `"127.0.0.1"` |
| Server Port box | `QSpinBox` | `portSpinBox` | Min `1024`, Max `65535`, Value `8080` |
| SHM container | `QWidget` | `shmPanel` | Contains `shmKeyEdit`, `semNameEdit` (+ optional `createIfMissingCheck`) |
| SHM key box | `QLineEdit` | `shmKeyEdit` | `"/os_chat_shm"` |
| Semaphore box | `QLineEdit` | `semNameEdit` | `"/os_chat_sem"` |
| Error/status text | `QLabel` | `statusLabel` | `""` |
| Message history | `QListWidget` | `messagesList` | Enable word-wrap if desired |
| Online users | `QListWidget` | `usersList` | Max width ~`200px` (or use `QSplitter`) |
| Chat input box | `QLineEdit` | `messageInput` | Disabled initially; `returnPressed` sends |
| Send button | `QPushButton` | `sendButton` | Disabled initially; `"Send"` |
| Bottom status bar | `QStatusBar` | `statusbar` | Holds a `QLabel` (`"Idle"`) for `onTelemetryUpdated` |

---

## 4. Rules for Wiring `MainWindow` to `include/IChatBackend.h`

### Rule 1: Talk ONLY to `IChatBackend*` (Keep Standalone `make ui` Working!)
Use `#ifdef HAS_SOCKET_BACKEND` and `#ifdef HAS_SHM_BACKEND` in `MainWindow.cpp` so `make ui` compiles without needing `src/socket/` or `src/shm/`:

```cpp
#include "IChatBackend.h"
#include "MockBackend.h"
#ifdef HAS_SOCKET_BACKEND
#include "SocketBackend.h"
#endif
#ifdef HAS_SHM_BACKEND
#include "ShmBackend.h"
#endif

static std::unique_ptr<IChatBackend> createBackend(int modeIndex) {
    if (modeIndex == 1) {
#ifdef HAS_SOCKET_BACKEND
        return std::make_unique<SocketBackend>();
#else
        return nullptr;
#endif
    }
    if (modeIndex == 2) {
#ifdef HAS_SHM_BACKEND
        return std::make_unique<ShmBackend>();
#else
        return nullptr;
#endif
    }
    return std::make_unique<MockBackend>();
}
```
If `createBackend(...)` returns `nullptr`, show `"Backend not included in standalone UI build (run 'make all')"` in `statusLabel` and return safely.

### Rule 2: Thread Safety (`Qt::QueuedConnection`) — VERY IMPORTANT
Socket and Shared Memory backends invoke `onMessageReceived`, `onUsersUpdated`, and `onTelemetryUpdated` from **background worker threads**.
In Qt, **only the main UI thread may touch widgets** — touching `messagesList` or `usersList` from a worker thread will randomly crash!

Always bridge callbacks using signals connected with `Qt::QueuedConnection`:
```cpp
// In MainWindow constructor (runs on UI thread):
connect(this, &MainWindow::messageReceivedSignal,
        this, &MainWindow::handleMessageReceived, Qt::QueuedConnection);
connect(this, &MainWindow::usersUpdatedSignal,
        this, &MainWindow::handleUsersUpdated, Qt::QueuedConnection);
connect(this, &MainWindow::telemetryUpdatedSignal,
        this, &MainWindow::handleTelemetryUpdated, Qt::QueuedConnection);
```
Then inside `onConnectClicked()` (**before** calling `backend_->connectSession(config)`):
```cpp
backend_->onMessageReceived = [this](const ChatMessage& msg) {
    emit messageReceivedSignal(
        QString::fromStdString(msg.sender),
        QString::fromStdString(msg.text),
        QString::fromStdString(msg.timestamp),
        msg.isSystem);
};
```

### Rule 3: Clean Shutdown in `~MainWindow()`
Always disconnect and destroy `backend_` in `~MainWindow()` before the window finishes closing:
```cpp
MainWindow::~MainWindow() {
    if (backend_) {
        backend_->disconnectSession();
        backend_.reset();
    }
}
```

---

## 5. How to Build, Test, and Know You're Done

1. Install Qt6 dev packages (see root `README.md` Section 3.1).
2. Run standalone UI mode:
   ```bash
   make ui
   ```
3. Verify against our locked user stories (`USER_STORIES.md`):
   - **US-1:** Mode dropdown switches cleanly and shows only the matching fields.
   - **US-2:** Empty username shows red error; Sockets/SHM stubs show their `lastError()` cleanly without crashing; `Connect` toggles to `Disconnect`.
   - **US-3:** Sending via `Send` button or `Enter` key displays `[HH:MM:SS] sender: text` in `Mock` mode.
   - **US-4:** Online users list updates on connect/disconnect and bottom status bar updates with telemetry.
4. Once `SocketBackend` and `ShmBackend` are ready, run `make run` to test the full integrated app!
