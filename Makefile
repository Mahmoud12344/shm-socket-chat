# File:    Makefile
# Owner:   Whole Team
# Purpose: One-command build & run shortcuts for each sub-team (Socket, SHM, UI).
# Why:     Lets every team compile and run ONLY their own part in an isolated
#          build_<team>/ folder without waiting on or breaking other teams.

.PHONY: help socket socket-test shm ui all run clean

# Default target: prints the one-line command for each team.
help:
	@echo "OS Chat — per-team commands:"
	@echo "  make socket-test - Build & run SocketServer smoke test (build_socket/)"
	@echo "  make socket      - Alias for make socket-test"
	@echo "  make shm     - Build & run Shared Memory CLI test (build_shm/)"
	@echo "  make ui      - Build & run Qt6 UI standalone with MockBackend (build_ui/)"
	@echo "  make all     - Build all targets together (build/)"
	@echo "  make run     - Build all and launch full Qt6 GUI (./build/os_chat_gui)"
	@echo "  make clean   - Remove all build directories"

# Backward-compatible alias for the SocketServer smoke test.
socket: socket-test

# Builds and runs the SocketServer smoke test (no SHM, no Qt6).
socket-test:
	cmake -S . -B build_socket -DBUILD_SOCKET=ON -DBUILD_SHM=OFF -DBUILD_UI=OFF
	cmake --build build_socket
	./build_socket/test_socket

# Builds and runs ONLY the Shared Memory backend + test_shm (no Sockets, no Qt6).
shm:
	cmake -S . -B build_shm -DBUILD_SOCKET=OFF -DBUILD_SHM=ON -DBUILD_UI=OFF
	cmake --build build_shm
	./build_shm/test_shm

# Builds and runs ONLY the Qt6 GUI using MockBackend (no Sockets, no SHM).
# If UI files haven't been created yet, prints instructions from src/ui/UI_SPEC.md cleanly.
ui:
	cmake -S . -B build_ui -DBUILD_SOCKET=OFF -DBUILD_SHM=OFF -DBUILD_UI=ON
	cmake --build build_ui
	@if [ -x ./build_ui/os_chat_gui ]; then \
		./build_ui/os_chat_gui; \
	else \
		echo "UI files not created yet! Follow src/ui/UI_SPEC.md to create:"; \
		echo "  src/ui/main.cpp, src/ui/MainWindow.h, src/ui/MainWindow.cpp, src/ui/MainWindow.ui"; \
	fi

# Builds everything together in build/ (skips GUI cleanly if Qt6 is not installed).
all:
	cmake -S . -B build -DBUILD_SOCKET=ON -DBUILD_SHM=ON -DBUILD_UI=ON
	cmake --build build

# Builds the integrated project and launches the full GUI (or prints hint if UI/Qt6 missing).
run: all
	@if [ -x ./build/os_chat_gui ]; then \
		./build/os_chat_gui; \
	else \
		echo "os_chat_gui was skipped (either src/ui/ files aren't created yet per src/ui/UI_SPEC.md,"; \
		echo "or Qt6 dev packages aren't installed: qt6-qtbase-devel / qt6-base-dev)."; \
	fi

# Removes all per-team and integrated build directories.
clean:
	rm -rf build build_socket build_shm build_ui
