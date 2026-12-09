# KDropShelf — KDE Plasma 6 Floating Staging Shelf

A native **Dropover-style floating drag-and-drop staging shelf** built for **KDE Plasma 6 Wayland** using **C++20**, **Qt 6**, **Kirigami 6**, **LayerShellQt**, **KGlobalAccel**, **KWindowEffects**, **KStatusNotifierItem**, and **KWin 6 scripting**.

## Screenshots

| Empty Shelf | Stacked Deck View | Expanded Item List | Kirigami 6 Settings |
| :---: | :---: | :---: | :---: |
| ![Empty Shelf](assets/screenshots/shelf_empty.png) | ![Stacked Deck View](assets/screenshots/shelf_deck.png) | ![Expanded Item List](assets/screenshots/shelf_list.png) | ![Kirigami 6 Settings](assets/screenshots/settings.png) |

## Features

- **Three native Wayland summoning triggers** (all toggleable live in Settings):
  - **Global Hotkey (`KGlobalAccel`)**: `Meta+Shift+D` (editable in Plasma System Settings → Shortcuts)
  - **KWin 6 Cursor Shake**: Rapidly shake the mouse cursor horizontally or vertically to summon the shelf right beside the pointer
  - **Screen-Edge Hot-Strip (`LayerShellQt`)**: Drag files to the Right, Left, or Top screen edge to reveal the shelf
- **Smart Placement & Smooth Repositioning**:
  - **Always appear next to mouse cursor** (configurable, enabled by default — automatically flips left near the right screen edge)
  - Drag the header bar (or empty shelf body) to reposition anywhere on screen; remembers your placement when cursor-placement is disabled
  - Frosted Breeze/Kirigami styling with KWin blur-behind (`KWindowEffects`) and pin-open mode
- **System Tray (`KStatusNotifierItem`)**: Quick toggle, paste from clipboard, clear shelf, and Settings dialog
- **Built-in Quick Actions**:
  - Multi-item or single-item native Wayland `QDrag` drag-out (pasted text snippets drag out strictly as plain text, never temp file paths)
  - One-click **Copy text** button & double-click copy on text rows
  - Async **Quick Archive** (`.tar.zst` with configurable Zstd level, or `.zip`)
  - **Copy Paths** (newline-separated, POSIX shell-quoted, or `file://` URI list)
  - **Paste from Clipboard** (files, screenshots/images, URLs, and plain text)
  - **KDE Connect Share** (device picker menu or auto-send to first reachable device)
  - **Dolphin Service Menu**: Right-click files in Dolphin → *Send to KDropShelf*

## Installation

### Download Precompiled Releases (No Build Required)

Ready-to-install precompiled Linux packages are published automatically on the **[KDropShelf Latest Release](https://github.com/jacostag/KDropShelf/releases/latest)** page:

- **Precompiled Binary Bundle**: `kdropshelf-0.1.1-linux-x86_64-bin.tar.gz`
- **Universal Tarball**: `kdropshelf-0.1.1-linux-x86_64.tar.gz`
- **Arch Linux (`kdropshelf` & `kdropshelf-bin`)**: `kdropshelf-0.1.1-1-x86_64.pkg.tar.zst` / `kdropshelf-bin-0.1.1-1-x86_64.pkg.tar.zst`
- **Fedora**: `kdropshelf-0.1.1-1.*.x86_64.rpm`
- **Debian Trixie**: `kdropshelf-0.1.1-debian-trixie-amd64.deb`
- **Ubuntu 25.04**: `kdropshelf-0.1.1-ubuntu-25.04-amd64.deb`

Visit the **[Releases](https://github.com/jacostag/KDropShelf/releases/latest)** tab of this repository to download the package for your distribution.

### Precompiled Binary Bundle / Universal Tarball (`.tar.gz`)

```bash
tar -xzf kdropshelf-0.1.1-linux-x86_64-bin.tar.gz
cd kdropshelf-0.1.1-linux-x86_64-bin
sudo ./install.sh
```

To install to a custom prefix (default is `/usr/local`), pass `PREFIX`:

```bash
PREFIX="$HOME/.local" ./install.sh
```

To uninstall later, run `sudo ./uninstall.sh` from the extracted directory.

### Arch Linux (`.pkg.tar.zst` / `PKGBUILD` / `kdropshelf-bin`)

Install the prebuilt package from GitHub Releases (no compilation needed):

```bash
sudo pacman -U kdropshelf-bin-0.1.1-1-x86_64.pkg.tar.zst
```

Or build from source locally using `packaging/PKGBUILD`:

```bash
cd packaging
makepkg -si
```

### Fedora (`.rpm`)

Install the prebuilt RPM from GitHub Releases:

```bash
sudo dnf install ./kdropshelf-0.1.1-*.x86_64.rpm
```

### Debian / Ubuntu (`.deb`)

Install the prebuilt `.deb` package for your release from GitHub Releases:

```bash
# Debian Trixie
sudo apt install ./kdropshelf-0.1.1-debian-trixie-amd64.deb

# Ubuntu 25.04
sudo apt install ./kdropshelf-0.1.1-ubuntu-25.04-amd64.deb
```

## Enable Background Service & KWin 6 Script

```bash
systemctl --user daemon-reload
systemctl --user enable --now kdropshelf
qdbus6 org.kde.KWin /KWin reconfigure
```

Press `Meta+Shift+D`, shake your mouse cursor rapidly, drag files to the screen edge, or click the **KDropShelf** system tray icon to summon the shelf.

## Build from Source

```bash
# Arch Linux / CachyOS dependencies:
sudo pacman -S --needed base-devel cmake ninja extra-cmake-modules \
  qt6-base qt6-declarative layer-shell-qt kglobalaccel ki18n \
  kcoreaddons kconfig kwindowsystem kstatusnotifieritem kirigami \
  kdeconnect zip zstd tar qt6-tools

# Configure, build, and test:
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure

# Install user-locally (~/.local) and enable systemd user service:
./scripts/install-local.sh
```

To uninstall a user-local install, run `./scripts/uninstall-local.sh`.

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

## Credits

Built with the help of **AI Google Gemini**.
