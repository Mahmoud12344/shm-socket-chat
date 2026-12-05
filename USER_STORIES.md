# OS Chat — Locked User Stories (Project Scope)

> **Purpose:** This file is our team's locked agreement on **what we are building** and **what we are NOT building**. Nobody needs to guess features or invent extra requirements.

---

## Locked User Stories (`US-1` to `US-10`)

### UI Team (1 Dev — `src/ui/`)

| ID | User Story | Owner | Done When (How We Test It) |
| --- | --- | --- | --- |
| **US-1** | As a user, I can pick a chat mode (`Mock`, `Sockets`, or `Shared Memory`) from a dropdown and see only the connection inputs for that mode. | UI Dev | Selecting `Mock` hides IP/Port/SHM fields; `Sockets` shows Host/IP/Port; `Shared Memory` shows SHM Key/Semaphore. |
| **US-2** | As a user, I can enter a username and click **Connect** (or **Disconnect**), and see a clear red error message if connecting fails without the app crashing. | UI Dev | Empty username or unimplemented/unreachable server shows a red error in `statusLabel` and keeps the app responsive. |
| **US-3** | As a user, I can type a message and press **Send** (or **Enter**) so everyone in the room sees `[HH:MM:SS] sender: text`. | UI Dev | In `Mock` mode, typing `"hello"` and pressing Enter clears the input box and appends `[HH:MM:SS] user1: hello` to the chat list. |
| **US-4** | As a user, I can see who is currently online in the sidebar and see live status text in the bottom status bar. | UI Dev | Connecting populates `Online Users` and updates the bottom status bar; disconnecting clears `Online Users` and resets status to `Idle`. |

### Socket Team (2 Devs — `src/socket/`)

| ID | User Story | Owner | Done When (How We Test It) |
| --- | --- | --- | --- |
| **US-5** | As a host user, I can start a TCP chat room on a port (default `8080`) so multiple users can connect over the network or `127.0.0.1`. | Sockets Dev 1 & 2 | Starting host (`isHost = true`) listens without error, accepts 2+ clients at the same time, and lets the host also send/receive messages. |
| **US-6** | As a client user, I can connect to a host's IP + port and exchange messages in real time with everyone else in the room. | Sockets Dev 1 & 2 | A message sent from Client A appears on the Host and on Client B immediately with `[HH:MM:SS]`. |
| **US-7** | As a user in a socket room, I see system notices when someone joins or leaves, see the online users list update, and the room stays alive if one client disconnects suddenly. | Sockets Dev 1 & 2 | Closing Client A (`Ctrl+C` or Disconnect) posts a leave notice, updates `onUsersUpdated`, and Client B + Host keep chatting without crashing. |

### Shared Memory Team (2 Devs — `src/shm/`)

| ID | User Story | Owner | Done When (How We Test It) |
| --- | --- | --- | --- |
| **US-8** | As a user on the same Linux machine, I can create or join a local shared-memory chat room using an SHM key (`/os_chat_shm`) and semaphore name (`/os_chat_sem`). | SHM Dev 1 & 2 | Launching Process 1 (`createIfMissing = true`) and Process 2 on the same machine connects both cleanly to the same shared memory block. |
| **US-9** | As a user in a shared-memory room, my messages reach other local processes in order without garbled or overwritten text, guarded by a POSIX semaphore. | SHM Dev 1 & 2 | Two terminals (or two GUI windows) sending messages rapidly both display every message cleanly with no corruption or deadlock. |
| **US-10** | As a user leaving a shared-memory room, my process unmaps memory cleanly, and when the last user leaves, `/dev/shm` resources are unlinked. | SHM Dev 1 & 2 | After all participants disconnect, `ls /dev/shm` shows no leftover `os_chat_*` files and a new session can start cleanly. |

---

## Explicitly OUT of Scope (Do NOT Build)

To keep the project simple and finishable on time, we are **NOT** building:
- User accounts, login screens, or passwords (anyone simply types a display username).
- Saving old chat history to a database or disk file.
- Private 1-on-1 direct messages (every room is a shared group chat).
- File transfers, emojis/stickers, images, or voice/video.
- Encryption / TLS / authentication tokens.
- Windows or macOS support (**Linux only**).
