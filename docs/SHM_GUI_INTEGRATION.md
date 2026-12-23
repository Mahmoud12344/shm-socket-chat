# Shared-memory GUI integration

The GUI, Mock, SHM backend, and socket backend all use the contract in
[include/IChatBackend.h](include/IChatBackend.h). Each room owns a worker (`RoomSession`) with a
`std::unique_ptr<IChatBackend>`. In SHM-enabled builds, the registry factory
constructs `ShmBackend` directly.

## Room workspace

First use opens a native setup wizard starting at backend selection and a Join
or Create choice. Chat clients then supply a session display name when needed,
followed by room details. Dedicated TCP hosts skip the chat profile. Subsequent Add room flows reuse the profile. Profile, rooms,
drafts, history and unread counts live in `SessionStore` for this process only.

A room name is NFC-normalized, case-folded, whitespace-simplified and NFC-normalized
again, then hashed as UTF-8 with SHA-256. Resource names are
`/oschat_v1_<hex>_shm` and `/oschat_v1_<hex>_sem`. Equivalent names join the same
room across processes. Advanced settings accepts an explicit resource pair;
Details exposes and copies it. Duplicate effective pairs select the open page.

Join takes the room name and shows a review page before connecting. The backend's
`inspectRoom()` reads a validated, read-only mapping under the existing semaphore.
It reports live participant names, capacities and message limits, without creating
objects, registering a user, posting events or starting a reader. The preview
runs on a worker and can be refreshed. Missing and full rooms disable Join.
The final join uses `createIfMissing = false`, so a disappeared room stays absent.

Create uses `createExclusively = true` and `O_CREAT | O_EXCL`. An existing object
produces an error instead of silently joining. Once creation succeeds, reconnect
can reuse the room or recreate it after final-user cleanup. The original CLI's
create-if-missing behavior remains available through its existing config default.

The sidebar selects a `RoomPage` without disconnecting other rooms. Every page
has its own draft, 1,000-message history, roster, state and metrics. Disconnect
preserves history. Close room disconnects, joins its worker, then removes its
session data. Profile edits require every room to be disconnected. Changing the
endpoint of a room with existing history opens a new page, preserving that history.

TCP Join collects an IPv4 address or localhost, port and an optional local label.
Host collects an optional server name, port and all-interface/localhost binding,
then opens ServerWindow. It uses SocketServer directly and creates zero local
chat clients. Open Local Client starts a separate chat connection, requesting a
profile only when needed. Socket-enabled builds register the real SocketBackend
for client connections at startup.
The TCP client uses bounded connect/send operations and a newline-framed reader.
The current server broadcasts sender-prefixed text and echoes to the sender.
Use distinct display names in a TCP conversation. Participant information and
latency are unavailable from this protocol and display as unknown in the UI.

## Dedicated server console

`src/socket/include/SocketServer.h` defines configuration, runtime snapshots,
stable client IDs and timestamped server events. The server tracks actual complete
received frames, logical broadcasts with successful recipient writes, recipient
deliveries, failed writes and application I/O bytes. Snapshots include genuine
remote endpoints and available socket buffer diagnostics. Client usernames are
labelled as reported prefixes observed in traffic; silent clients stay unnamed.

ServerSession serializes start/stop/admin commands on a Qt worker thread and
publishes snapshots once per second. Reader/accept events queue activity records
to the GUI. ServerWindow contains configuration, connection addresses with copy,
a client table, uptime, counters, bounded activity logs and expandable diagnostics.
Closing joins every server handler before releasing its callback owner.

Localhost binding advertises only the loopback connection address. All-interface
binding also lists active non-loopback IPv4 interface addresses. Routing and
firewall policy determine whether another computer can reach those addresses.

## Shared interface

`ConnectionConfig` uses the original flat fields: `username`, `shmKey`,
`semName`, `createIfMissing`, `isHost`, `ip`, and `port`.
The backend maps exactly `sizeof(ShmRingBuffer)`; its capacity is fixed at
16 participants and 32 records. The GUI shows that capacity.

The original lifecycle methods remain the entry points:

```cpp
bool connectSession(const ConnectionConfig& config);
void disconnectSession();
std::string lastError() const;
```

The shared contract additionally requires:

```cpp
bool inspectRoom(const ConnectionConfig& config, RoomInfo& info, std::string& error);
bool isConnected() const;
bool trySendMessage(const std::string& text, std::string& error);
```

The original `void sendMessage(text)` remains available to CLI callers.
The checked operation returns true after publication succeeds. The GUI keeps
its composer draft if it returns false.

`ChatMessage` keeps sender, text, textual timestamp and system flag, and adds
`ownWrite` plus a full `observedAt` system-clock time point. The CLI continues
printing its textual timestamp. The window converts `observedAt` to QDateTime.

The original public message, roster and textual telemetry callbacks remain.
`onStatsUpdated(const Telemetry&)` supplies structured session counts,
online users, optional latency and detail. SHM supplies no latency measurement.
The window displays an em dash for an absent value.

## Connect and disconnect

The window validates settings and advances the room's connection generation.
It queues an open operation on that room's Qt worker thread. The worker obtains
the backend from the existing registry and assigns callbacks before connecting.
A failed connection reports `lastError()`, joins and destroys the failed instance,
and leaves the room page available for Retry or Connection settings.

Callbacks stay fixed for the lifetime of a connected session. At shutdown the
window first advances the room generation, then queues `disconnectSession()`
on its worker. That method stops and joins the reader while its callback owner
still exists. Only after the join does the worker destroy the backend.

All bridge signals carry the room ID and generation captured when their callback
was installed. A receiving slot rejects an older generation or a closed room. This also handles a signal
that was already in Qt's queue before disconnect.

The same callback rules apply to the simulated Mock. Lifecycle and send
operations run serially on each room's Qt worker thread. Callbacks only copy values and enqueue Qt
signals; they must never call back into the backend.

## Send and receive

1. Clicking Send or pressing Enter submits the room composer draft.
2. The room worker calls `IChatBackend::trySendMessage()` with UTF-8 text.
3. SHM validates the 255-byte payload limit and rejects embedded NUL.
4. Under the named semaphore it writes the next ring slot and publishes
   `writeSeq` last. It records that sequence in a process-local ownership array.
5. A successful publication increments Sent and allows the GUI to clear input.
6. Each participant's reader polls with its own private sequence cursor and
   copies new records and the roster under the semaphore.
7. Comparing the full sequence with the local ownership array identifies an
   own message even when two users have the same name and send identical text.
8. After releasing the semaphore, the reader calls `onMessageReceived`.
   Incoming user records increment Received; system records do not.
9. The worker callback emits a queued Qt signal. The GUI thread checks the
   room ID and generation, stores the message and renders the bubble.

The named semaphore protects the shared ring and process-local ownership reads
and writes. A backend-local mutex serializes structured metrics updates and
emissions from send and reader threads. Message callbacks run outside both locks.
Structured telemetry callbacks run under the metrics mutex and only enqueue
GUI events.

## Limits

SHM usernames permit at most 31 UTF-8 bytes. The ring retains 32 records,
including system events. A reader that falls behind skips overwritten records.
The local GUI retains up to 1,000 observed events. New participants start at
the current sequence and receive their own join plus subsequent records.

Both processes must use the same memory and semaphore names. A process killed
while holding the semaphore can leave timed waits failing. Existing final-user
cleanup also has a race with simultaneous room creation because retiring the
SHM name and semaphore name involves separate kernel operations. Sequential
disconnect and recreate is supported.

Unexpected transport loss is reported through the shared `onConnectionLost`
callback. RoomSession queues cleanup on its owning worker, then reports the
room ID and connection generation to the window. The window preserves drafts
and history, records one disconnect event, and offers Retry. Explicit disconnect
suppresses the socket client's loss callback.

## Build and verification

```sh
make all
./build/os_chat_gui

cmake --build build --target test_shm_contract test_room_workspace test_socket_client test_server_console
./build/test_shm_contract
./build/test_socket_client
QT_QPA_PLATFORM=offscreen ./build/test_room_workspace
./build/test_server_runtime
QT_QPA_PLATFORM=offscreen ./build/test_server_console
```

Run two GUI processes and open Shared Memory rooms with the same room name.
Choose Create in the first process and Join in the second. Review the participants
and settings before joining. Use Advanced to specify IPC names explicitly for
interoperability with existing CLI rooms.

The contract regression uses a unique room. It checks retained records after
ring rollover, exact authorship, NUL rejection, disconnect waiting for an active
callback, and the 16-user limit.

For CLI interoperability, launch `./build/test_shm /my_room /my_sem` and use
that pair in the window. No arguments retains the CLI's default pair.
`make ui` builds the mock-only GUI; the SHM-only CLI build requires no Qt.
