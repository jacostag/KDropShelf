# KDropShelf

A native **Dropover-style floating drag-and-drop staging shelf** built for **KDE Plasma 6 Wayland** using C++20, Qt 6, Kirigami 6, `LayerShellQt`, `KGlobalAccel`, `KWindowEffects`, `KStatusNotifierItem`, and KWin 6 scripting.

## Features

- **Three native Wayland summoning triggers** (all toggleable live in Settings):
  - **Global Hotkey (`KGlobalAccel`)**: `Meta+Shift+D` (editable in Plasma System Settings → Shortcuts)
  - **KWin 6 Cursor Shake**: Rapidly shake the mouse cursor to summon the shelf right at the pointer
  - **Screen-Edge Hot-Strip (`LayerShellQt`)**: Drag files to the Right, Left, or Top screen edge to reveal the shelf
- **System Tray (`KStatusNotifierItem`)**: Quick toggle, clipboard paste, clear shelf, and Settings dialog
- **Single Repositionable, Pinnable Floating Shelf**:
  - Frosted Breeze/Kirigami styling with KWin blur-behind (`KWindowEffects`)
  - Drag the header bar to reposition anywhere on screen
  - Compact stacked-card deck view + expandable item list with image thumbnails
  - Ephemeral staging (materialized snippets live under `$XDG_RUNTIME_DIR/kdropshelf/` and clean up on exit)
- **Built-in Quick Actions**:
  - Multi-item or single-item native Wayland `QDrag` drag-out
  - Async **Quick Archive** (`.tar.zst` with configurable Zstd level, or `.zip`)
  - **Copy Paths** (newline-separated, POSIX shell-quoted, or `file://` URI list)
  - **Paste from Clipboard** (files, screenshots/images, URLs, and text)
  - **KDE Connect Share** (device picker menu or auto-send to first reachable device)
  - **Dolphin Service Menu**: Right-click files in Dolphin → *Send to KDropShelf*

## Dependencies (Arch Linux / CachyOS)

```bash
sudo pacman -S --needed base-devel cmake ninja extra-cmake-modules \
  qt6-base qt6-declarative layer-shell-qt kglobalaccel ki18n \
  kcoreaddons kconfig kwindowsystem kstatusnotifieritem kio kirigami \
  kdeconnect zip zstd tar qt6-tools
```

## Build & Test

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## User-Local Installation (`~/.local`)

```bash
./scripts/install-local.sh
```

To uninstall:

```bash
./scripts/uninstall-local.sh
```

## Arch Linux `PKGBUILD`

```bash
cd packaging
makepkg -si
```

## CLI & D-Bus Control

```bash
kdropshelf --toggle
kdropshelf --show
kdropshelf --hide
kdropshelf --summon 640,400
kdropshelf --add /path/to/file1.png /path/to/file2.pdf
kdropshelf --settings

# Or directly via Session D-Bus:
qdbus6 org.kde.kdropshelf /Shelf org.kde.kdropshelf.Shelf.Toggle
```
