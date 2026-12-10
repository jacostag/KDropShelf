<p align="center">
  <img src="assets/icons/hicolor/scalable/apps/kdropshelf.svg" alt="KDropShelf App Icon" width="96" height="96">
</p>

<h1 align="center">KDropShelf — KDE Plasma 6 Floating Staging Shelf</h1>

A native **Dropover-style floating drag-and-drop staging shelf** built for **KDE Plasma 6 Wayland** using **C++20**, **Qt 6**, **Kirigami 6**, **LayerShellQt**, **KGlobalAccel**, **KWindowEffects**, **KStatusNotifierItem**, **Plasma 6 Plasmoid**, and **KWin 6 scripting**.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/demo_dark.gif">
    <source media="(prefers-color-scheme: light)" srcset="assets/screenshots/demo.gif">
    <img alt="KDropShelf Demo — Shake cursor, drop files, Quick Look, drag out" src="assets/screenshots/demo.gif" width="720">
  </picture>
</p>

## Screenshots

| Empty Shelf | Stacked Deck View | Expanded Item List |
| :---: | :---: | :---: |
| <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_empty_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_empty.png"><img alt="Empty Shelf" src="assets/screenshots/shelf_empty.png"></picture> | <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_deck_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_deck.png"><img alt="Stacked Deck View" src="assets/screenshots/shelf_deck.png"></picture> | <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_list_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_list.png"><img alt="Expanded Item List" src="assets/screenshots/shelf_list.png"></picture> |

| Quick Inline Preview (Spacebar) | LAN HTTP QR Share | Kirigami 6 Settings |
| :---: | :---: | :---: |
| <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_preview_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_preview.png"><img alt="Quick Inline Preview" src="assets/screenshots/shelf_preview.png"></picture> | <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_lan_share_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_lan_share.png"><img alt="LAN HTTP QR Share" src="assets/screenshots/shelf_lan_share.png"></picture> | <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/settings_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/settings.png"><img alt="Kirigami 6 Settings" src="assets/screenshots/settings.png"></picture> |

## Features

- **Native Wayland Summoning & Plasma 6 Integration** (all toggleable live in Settings):
  - **Global Hotkeys (`KGlobalAccel`)**: `Meta+Shift+D` (toggle shelf) and `Meta+Shift+V` (send clipboard directly to shelf), editable in Plasma System Settings → Shortcuts
  - **KWin 6 Cursor Shake**: Rapidly shake the mouse cursor horizontally or vertically to summon the shelf right beside the pointer
  - **Screen-Edge Hot-Strip (`LayerShellQt`)**: Drag files to the Right, Left, or Top screen edge to reveal the shelf
  - **Plasma 6 Panel Widget (`org.kde.kdropshelf.applet`)**: Add KDropShelf to your Plasma panel for click-to-toggle, direct drag-and-drop staging onto the panel icon, and quick actions
  - **Opt-in Clipboard Watch**: Automatically stage and summon the shelf when copying to clipboard (`QClipboard` + Klipper D-Bus)
  - **System Tray (`KStatusNotifierItem`) & Autostart at Login**: Custom Breeze Light & Dark 22px tray icons (Active with Plasma blue dot vs. muted Idle) and live-synced Autostart toggle in Settings (`kdropshelf.service` systemd user unit with `~/.config/autostart` fallback)
- **Multi-Shelf, Multi-Select & Smart Placement**:
  - **Multiple Named Shelves**: Spawn independent floating shelves via `+`, tray menu, or `--new-shelf`; double-click any shelf title to rename inline
  - **Multi-Select in Expanded List**: `Ctrl+Click`, `Shift+Click`, and `Ctrl+A` to select a subset of staged items so drag-out, Archive, Copy Paths, LAN Share, KDE Connect, Image/PDF tools, and Custom Actions act on only the selected items (`Esc` to deselect)
  - **1-Step Undo (`Ctrl+Z` + Toast)**: Accidental Clear or Remove actions preserve temporary blobs and can be restored immediately via `Ctrl+Z` or the 6-second **Undo** toast button
  - **Always appear next to mouse cursor** (configurable, enabled by default — automatically flips left near the right screen edge)
  - Drag the header bar (or empty shelf body) to reposition anywhere on screen; optional **Session Persistence** across restarts; dismissible **First-Run Onboarding Card** on initial launch
  - Frosted Breeze/Kirigami styling with KWin blur-behind (`KWindowEffects`), pin-open mode, and full **Keyboard Navigation** (`Ctrl+V`, `Ctrl+C`, `Ctrl+A`, `Ctrl+Z`, `Up`/`Down`, `Enter`, `Delete`, `Tab`/`Ctrl+L`, `Ctrl+N`, `Space`, `Esc`)
- **Built-in Quick Actions & Staging Tools**:
  - **Copy / Move Drag-Out Modes**: Icon-only bottom-bar toggle, `Shift`-modifier flip during Wayland `QDrag`, and optional **Auto-clear after drag-out** (pasted text snippets drag out strictly as plain text, never temp file paths)
  - **Quick Inline Preview (Spacebar / Quick Look)**: Press `Space` or click the eye icon to preview images (`W × H`), text/code files, PDFs (Page 1 via `pdftoppm`), or file/folder/URL metadata with `Left`/`Right` stepping
  - **Inline Text Snippet Editor**: Edit staged text snippets directly inside the shelf, copy with one click, or save as `.txt` / `.md`
  - **Quick Image & PDF Actions**: One-click **Combine Images to PDF** (auto-oriented US Letter pages via Qt 6 `QPdfWriter`), Convert to **PNG / JPEG / WebP**, **Shrink for Chat** (max 1600px), or **Strip EXIF metadata** (zero extra dependencies)
  - **Batch Rename**: Non-destructive prefix, suffix, sequential numbering, and filename normalization with live preview
  - **Temporary LAN HTTP Share (QR Code)**: Ephemeral local download page with a random URL token and scannable QR code for phones/laptops on the same Wi-Fi
  - **Async Quick Archive** (`.tar.zst` with configurable Zstd level, or `.zip`), **Copy Paths** (`newline` / `quoted` / `uri`), **KDE Connect Share**, **Custom Action Command**, and **Dolphin Service Menu** (*Send to KDropShelf*)

## Custom Actions

In **Settings → Custom Actions**, you can add as many custom shell actions as you want, toggle each one on/off with a checkbox, or start from the 4 pre-populated disabled examples. When one or more actions are enabled, a **Custom Actions** (terminal icon) button appears in the shelf's bottom bar and opens a list of all enabled actions by name:

1. KDropShelf materializes all staged items (including clipboard images and text snippets) to local paths.
2. Placeholders are replaced with safely POSIX single-quoted paths:
   - `%F` — **all** staged file paths, space-separated (e.g. `'/tmp/a.png' '/tmp/b.pdf'`)
   - `%f` — the **first** staged file path (e.g. `'/tmp/a.png'`)
3. The command runs asynchronously via `/bin/sh -c "<command>"`.
4. If the command exits `0` and prints an `http://` or `https://` URL to stdout, KDropShelf **automatically copies the URL to your clipboard** and shows a toast; otherwise it displays stdout (or stderr on failure).

### Examples

| Use case | Label | Command |
| :--- | :--- | :--- |
| **Upload first file to 0x0.st** (auto-copies link) | `Upload to 0x0.st` | `curl -sF file=@%f https://0x0.st` |
| **Upload via rclone** (Nextcloud / S3 / Drive) | `Upload to Cloud` | `rclone copy %F remote:DropShelf/` |
| **Optimize PNG/JPEG images in place** | `Optimize Images` | `for f in %F; do magick "$f" -strip -quality 82 "$f"; done && echo "Optimized"` |
| **Send all files over `scp`** | `SCP to Server` | `scp %F user@myserver:~/inbox/ && echo "Uploaded to server"` |
| **Open staged files in Kate** | `Open in Kate` | `kate %F` |
| **Compute SHA-256 checksums & copy** | `Copy SHA-256` | `sha256sum %F \| wl-copy && echo "SHA-256 copied"` |
| **Run your own script** | `My Workflow` | `~/bin/process-drop.sh %F` |

## Installation

### Download Precompiled Releases (No Build Required)

Ready-to-install precompiled Linux packages are published automatically on the **[KDropShelf Latest Release](https://github.com/jacostag/KDropShelf/releases/latest)** page:

- **Precompiled Binary Bundle**: `kdropshelf-0.1.4-linux-x86_64-bin.tar.gz`
- **Universal Tarball**: `kdropshelf-0.1.4-linux-x86_64.tar.gz`
- **Arch Linux (`kdropshelf` & `kdropshelf-bin`)**: `kdropshelf-0.1.4-1-x86_64.pkg.tar.zst` / `kdropshelf-bin-0.1.4-1-x86_64.pkg.tar.zst`
- **Fedora**: `kdropshelf-0.1.4-1.*.x86_64.rpm`
- **Debian Trixie**: `kdropshelf-0.1.4-debian-trixie-amd64.deb`
- **Ubuntu 25.04**: `kdropshelf-0.1.4-ubuntu-25.04-amd64.deb`

Visit the **[Releases](https://github.com/jacostag/KDropShelf/releases/latest)** tab of this repository to download the package for your distribution.

### Precompiled Binary Bundle / Universal Tarball (`.tar.gz`)

```bash
tar -xzf kdropshelf-0.1.4-linux-x86_64-bin.tar.gz
cd kdropshelf-0.1.4-linux-x86_64-bin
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
sudo pacman -U kdropshelf-bin-0.1.4-1-x86_64.pkg.tar.zst
```

Or build from source locally using `packaging/PKGBUILD`:

```bash
cd packaging
makepkg -si
```

### Fedora (`.rpm`)

Install the prebuilt RPM from GitHub Releases:

```bash
sudo dnf install ./kdropshelf-0.1.4-*.x86_64.rpm
```

### Debian / Ubuntu (`.deb`)

Install the prebuilt `.deb` package for your release from GitHub Releases:

```bash
# Debian Trixie
sudo apt install ./kdropshelf-0.1.4-debian-trixie-amd64.deb

# Ubuntu 25.04
sudo apt install ./kdropshelf-0.1.4-ubuntu-25.04-amd64.deb
```

## Enable Background Service & KWin 6 Script

You can enable autostart directly inside **KDropShelf Settings → General → Autostart**, or from the terminal:

```bash
systemctl --user daemon-reload
systemctl --user enable --now kdropshelf
qdbus6 org.kde.KWin /KWin reconfigure
```

Press `Meta+Shift+D`, press `Meta+Shift+V` to send clipboard items, shake your mouse cursor rapidly, drag files to the screen edge, or click the **KDropShelf** panel widget / system tray icon to summon the shelf.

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
kdropshelf --paste
kdropshelf --clear
kdropshelf --new-shelf "Slides"
kdropshelf --settings

# Or directly via Session D-Bus:
qdbus6 org.kde.kdropshelf /Shelf org.kde.kdropshelf.Shelf.Toggle
```

## Credits

Built with the help of **AI Google Gemini**.

## License

Licensed under the **GNU General Public License v3.0 or later** ([GPL-3.0-or-later](LICENSE)).
