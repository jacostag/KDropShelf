<p align="center">
  <img src="assets/icons/hicolor/scalable/apps/kdropshelf.svg" alt="KDropShelf App Icon" width="96" height="96">
</p>

<h1 align="center">KDropShelf</h1>

<p align="center">
  <a href="https://github.com/jacostag/KDropShelf/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/jacostag/KDropShelf/actions/workflows/ci.yml/badge.svg"></a>
  <a href="https://github.com/jacostag/KDropShelf/releases/latest"><img alt="Latest Release" src="https://img.shields.io/github/v/release/jacostag/KDropShelf"></a>
  <img alt="Platform: KDE Plasma 6 Wayland" src="https://img.shields.io/badge/Plasma_6-Wayland-1d99f3?logo=kde&logoColor=white">
  <img alt="Nix Flake" src="https://img.shields.io/badge/Nix-Flake-5277c3?logo=nixos&logoColor=white">
  <a href="LICENSE"><img alt="License: GPL-3.0-or-later" src="https://img.shields.io/badge/license-GPL--3.0--or--later-green"></a>
</p>

<p align="center"><em>A Dropover-style floating drag-and-drop staging shelf for KDE Plasma 6 Wayland — without the clutter.</em></p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/demo_dark.gif">
    <source media="(prefers-color-scheme: light)" srcset="assets/screenshots/demo.gif">
    <img alt="KDropShelf Demo — Shake cursor, drop files, Quick Look, drag out" src="assets/screenshots/demo.gif" width="720">
  </picture>
</p>

<p align="center">
  <a href="#why-kdropshelf">Why KDropShelf</a> ·
  <a href="#screenshots">Screenshots</a> ·
  <a href="#features">Features</a> ·
  <a href="#install">Install</a> ·
  <a href="#quick-start">Quick Start</a> ·
  <a href="#documentation">Docs</a> ·
  <a href="#troubleshooting">Troubleshooting</a> ·
  <a href="#license">License</a>
</p>

## Why KDropShelf

Dragging files across workspaces, maximized windows, or monitors on Linux is awkward. **KDropShelf** gives you a native Plasma 6 Wayland shelf right beside your cursor so you can collect files, clipboard images, and text snippets first, then drop or process them all at once.

| Approach | Native Plasma 6 Wayland | Shake / Hot-Edge / Hotkey | Built-in Quick Tools | Notes |
| :--- | :---: | :---: | :---: | :--- |
| Manual alt-tab dragging | — | — | — | Breaks focus across workspaces |
| Clipboard managers | Partial | Hotkey only | No | One item stream, no drag-out deck |
| Electron / cross-platform tools | No | Limited | Limited | High RAM, broken LayerShell positioning |
| **KDropShelf** | **Yes (`C++20` / `Qt 6`)** | **Yes** | **Yes** | Frosted Breeze blur, tiny RAM footprint |

### KDropShelf vs. Dropover (macOS)

KDropShelf is inspired by **Dropover**, built from scratch for KDE Plasma 6 Wayland.

| Feature | KDropShelf | Dropover |
| :--- | :--- | :--- |
| Platform | KDE Plasma 6 Wayland (Linux) | macOS |
| License & price | Free & open source (`GPL-3.0-or-later`) | Proprietary (free trial, paid Pro one-time purchase) |
| Summon triggers | Cursor shake, hot-edge strip, global hotkeys, panel widget, tray | Cursor shake, hotkey, notch trigger |
| Shelf management | Named shelves, deck/list view, multi-select, Copy/Move toggle, Undo | Named/color-coded shelves, pinned & recent shelves, Watch Folders |
| Clipboard staging | Yes (`Meta+Shift+V`) | Yes |
| Built-in tools | Quick Look (`Space`), image tools (PDF/convert/shrink/EXIF), batch rename, `.tar.zst`/`.zip` | Quick Look, image resize/convert, OCR, ZIP, Instant Actions |
| Sharing | Temporary LAN HTTP + QR code, KDE Connect | Dropover Cloud, third-party clouds (iCloud, Dropbox, Drive, S3, Imgur), AirDrop |
| Automation | JSON custom actions (`~/.config/kdropshelf/actions/`), CLI & Session D-Bus API | macOS Shortcuts, custom scripts, Raycast/Alfred |

## Screenshots

| Empty Shelf | Stacked Deck View | Expanded Item List |
| :---: | :---: | :---: |
| <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_empty_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_empty.png"><img alt="Empty Shelf" src="assets/screenshots/shelf_empty.png"></picture> | <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_deck_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_deck.png"><img alt="Stacked Deck View" src="assets/screenshots/shelf_deck.png"></picture> | <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_list_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_list.png"><img alt="Expanded Item List" src="assets/screenshots/shelf_list.png"></picture> |

| Quick Inline Preview (Spacebar) | LAN HTTP QR Share | Kirigami 6 Settings |
| :---: | :---: | :---: |
| <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_preview_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_preview.png"><img alt="Quick Inline Preview" src="assets/screenshots/shelf_preview.png"></picture> | <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/shelf_lan_share_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/shelf_lan_share.png"><img alt="LAN HTTP QR Share" src="assets/screenshots/shelf_lan_share.png"></picture> | <picture><source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/settings_dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/screenshots/settings.png"><img alt="Kirigami 6 Settings" src="assets/screenshots/settings.png"></picture> |

## Features

- **Native Plasma 6 Summoning:** `Meta+Shift+D` toggle, `Meta+Shift+V` clipboard-to-shelf (`KGlobalAccel`), KWin 6 cursor shake, `LayerShellQt` screen-edge hot-strip with animated dwell glow, Plasma 6 panel widget (live item badge + paused state), and system tray with one-click pause/resume.
- **Multi-Shelf & Multi-Select:** Independent named floating shelves, fanned thumbnail deck view, `Ctrl`/`Shift` multi-select, inline snippet editing, drag-out **Copy / Move** toggle pill, 1-step Undo (`Ctrl+Z` + toast), and optional session persistence.
- **Quick Tools Built In:** Inline Quick Look (`Space`) for images, text/code, and PDFs; Combine Images to PDF, Convert (PNG/JPEG/WebP), Shrink for Chat, Strip EXIF; Batch Rename; async `.tar.zst` / `.zip` Archive; temporary LAN HTTP Share with QR code; KDE Connect Share; Dolphin service menu; and per-file JSON [Custom Actions](docs/CUSTOM_ACTIONS.md).
- **Lightweight & Clean:** Pure C++20 / Qt 6 / Kirigami 6 with stripped LTO release builds and software-rendered QML card surfaces (~70% lower idle RAM).

## Install

All precompiled `x86_64` releases are published on the **[Latest Release](https://github.com/jacostag/KDropShelf/releases/latest)** page with `SHA256SUMS.txt`.

### AppImage (Portable, Any Distro)

```bash
chmod +x kdropshelf-*-x86_64.AppImage
./kdropshelf-*-x86_64.AppImage
```

> **Note:** AppImage runs cleanly as a standalone binary. For the KWin 6 cursor-shake script, Dolphin service menu, and Plasma 6 panel widget, prefer your distro package below or install from the tarball bundle.

### Nix / NixOS (Flake, `x86_64-linux` & `aarch64-linux`)

Install permanently into your Nix profile:

```bash
nix profile install github:jacostag/KDropShelf
```

Update or remove later:

```bash
nix profile upgrade KDropShelf
nix profile remove KDropShelf
```

Or run once / enter a development shell without installing:

```bash
nix run github:jacostag/KDropShelf
nix develop github:jacostag/KDropShelf
```

Pin a specific release tag with `github:jacostag/KDropShelf/v0.4.1`.

<details>
<summary><strong>NixOS declarative flake configuration</strong></summary>

```nix
# flake.nix
inputs.kdropshelf.url = "github:jacostag/KDropShelf";

# Pass inputs via specialArgs, then in configuration.nix:
environment.systemPackages = [
  inputs.kdropshelf.packages.${pkgs.system}.default
];
```

</details>

### Arch Linux / AUR

Install a prebuilt `.pkg.tar.zst` from **[Releases](https://github.com/jacostag/KDropShelf/releases/latest)**:

```bash
sudo pacman -U kdropshelf-bin-*.pkg.tar.zst
```

Every release also publishes AUR-ready `PKGBUILD` + `.SRCINFO` files for `kdropshelf` and `kdropshelf-bin` (`kdropshelf-*-aur-pkgbuilds.tar.gz`). When published to AUR:

```bash
yay -S kdropshelf-bin   # prebuilt binary
yay -S kdropshelf       # build from source
```

### Fedora (`.rpm`)

```bash
sudo dnf install ./kdropshelf-*.x86_64.rpm
```

### Debian Trixie & Ubuntu 25.04 (`.deb`)

```bash
# Debian Trixie
sudo apt install ./kdropshelf-*-debian-trixie-amd64.deb

# Ubuntu 25.04
sudo apt install ./kdropshelf-*-ubuntu-25.04-amd64.deb
```

### Precompiled Tarball (`.tar.gz`)

```bash
tar -xzf kdropshelf-*-linux-x86_64-bin.tar.gz
cd kdropshelf-*-linux-x86_64-bin
sudo ./install.sh
```

To uninstall later, run `sudo ./uninstall.sh` from the extracted folder.

### Flatpak & Snap *(Draft / Experimental)*

Experimental manifests are available at [`packaging/experimental/flatpak/org.kde.kdropshelf.yml`](packaging/experimental/flatpak/org.kde.kdropshelf.yml) and [`packaging/experimental/snap/snapcraft.yaml`](packaging/experimental/snap/snapcraft.yaml). They are **not** published to Flathub or the Snap Store because sandboxed packages restrict `LayerShellQt`, `KGlobalAccel`, KWin 6 scripts, Dolphin service menus, and Plasma 6 Plasmoids.

<details>
<summary><strong>Build from Source</strong> (including ARM64 / <code>aarch64</code>)</summary>

```bash
# Arch Linux / CachyOS dependencies:
sudo pacman -S --needed base-devel cmake ninja extra-cmake-modules \
  qt6-base qt6-declarative layer-shell-qt kglobalaccel ki18n \
  kcoreaddons kguiaddons kconfig kwindowsystem kstatusnotifieritem kirigami \
  qqc2-desktop-style kdeconnect zip zstd tar qt6-tools

# Configure, build, and test:
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure

# Run directly from the build tree without shadowing /usr/bin/kdropshelf:
./build/bin/kdropshelf
```

> **Tip:** Avoid installing unreleased dev builds into `~/.local/bin` if a distro package already owns `/usr/bin/kdropshelf` — `~/.local/bin` takes priority in `PATH` and will shadow future package updates.

</details>

## Quick Start

Launch **KDropShelf** from your application menu (or run `kdropshelf`), then enable login autostart in **Settings → General → Autostart** — this uses standard XDG Autostart (`~/.config/autostart/org.kde.kdropshelf.desktop`) and needs no systemd setup.

To reload the KWin 6 cursor-shake script manually (if needed):

```bash
qdbus6 org.kde.KWin /KWin reconfigure
```

<details>
<summary>Optional: run via systemd user unit instead</summary>

```bash
systemctl --user daemon-reload
systemctl --user enable --now kdropshelf
```

</details>

Press **`Meta+Shift+D`**, press **`Meta+Shift+V`** to stage clipboard contents, shake your cursor rapidly, drag files to a screen edge, or click the **KDropShelf** panel widget / tray icon.

## IPC & CLI Control

KDropShelf exposes both CLI subcommands (forwarding to the running instance and failing fast with exit code `1` if not running or disabled) and a Session D-Bus control API.

| Command | Description |
| :--- | :--- |
| `kdropshelf toggle\|show\|hide [--shelf <id>]` | Toggle, show, or hide a shelf |
| `kdropshelf add <uri...> [--shelf <id>]` | Stage files or URIs |
| `kdropshelf add-text <text> [--shelf <id>]` | Stage a plain-text snippet |
| `kdropshelf list [--shelf <id>] [--json]` | List staged items |
| `kdropshelf remove <index\|id> [--shelf <id>]` | Remove an item by index or ID |
| `kdropshelf clear\|undo [--shelf <id>]` | Clear a shelf or undo last removal |
| `kdropshelf pin [on\|off] [--shelf <id>]` | Pin or unpin a shelf |
| `kdropshelf pause [on\|off\|toggle]` | Pause or resume triggers |
| `kdropshelf shelves [--json]` / `status [--json]` | Inspect shelves and app state |
| `kdropshelf new-shelf [title]` / `reload-config` | Spawn a shelf or reload `kdropshelfrc` |

```bash
kdropshelf add ~/report.pdf --shelf 0
kdropshelf list --json
qdbus6 org.kde.kdropshelf /Control org.kde.kdropshelf.Control.ListShelvesJson
```

The `/Control` object (`org.kde.kdropshelf.Control`) provides `Show`, `Hide`, `Toggle`, `NewShelf`, `AddUris`, `AddText`, `ListItemsJson`, `ListShelvesJson`, `RemoveAt`, `RemoveById`, `Clear`, `Undo`, `SetPinned`, `SetTriggersPaused`, `ToggleTriggersPaused`, `ReloadConfig`, and `StatusJson`. The legacy `/Shelf` (`org.kde.kdropshelf.Shelf`) interface remains unchanged for backwards compatibility.

> [!WARNING]
> Disabling **IPC** in Settings unregisters the entire `org.kde.kdropshelf` Session D-Bus service. KWin cursor-shake/tracking triggers, the Plasma 6 panel widget, and CLI/D-Bus commands will stop working until IPC is re-enabled.

## Documentation

- **[Custom Actions](docs/CUSTOM_ACTIONS.md)** — Per-file JSON actions under `~/.config/kdropshelf/actions/` with regex matching and live reload
- **[Keybindings & Gestures](docs/KEYBINDINGS.md)** — Global hotkeys, keyboard navigation, and drag modifiers
- **[CLI & D-Bus Control](docs/CLI_DBUS.md)** — CLI subcommands, legacy flags, and Session D-Bus API (`/Shelf` and `/Control`)
- **[Changelog](CHANGELOG.md)** — Plain-English release history

## Troubleshooting

- **Update check shows an older version after upgrading:** Run `which -a kdropshelf`. If `~/.local/bin/kdropshelf` appears above `/usr/bin/kdropshelf`, remove the stale local binary and restart KDropShelf (autostart automatically repairs stale `Exec=` paths on launch).
- **Cursor shake isn't triggering:** Verify the KWin 6 script is enabled in **System Settings → Window Management → KWin Scripts → KDropShelf Cursor Shake**, then run `qdbus6 org.kde.KWin /KWin reconfigure`.
- **Triggers aren't responding:** Check the system tray icon — if it is grayed out, left-click it (or click **Resume** in the shelf banner) to unpause triggers.
- **No frosted blur behind the shelf:** Ensure **Blur** is enabled in **System Settings → Desktop Effects** on KDE Plasma 6 Wayland.

## Credits

Built with the help of **AI Google Gemini**.

## License

Licensed under the **GNU General Public License v3.0 or later** ([GPL-3.0-or-later](LICENSE)).
