# Changelog

All notable changes to **KDropShelf** are documented in this file.

## [v0.1.1] - 2026-12-09

### Fixed
- **Reposition anywhere on screen**: Fixed Wayland `LayerShellQt` margin commits and frame-synced drag deltas so the floating shelf can be smoothly repositioned anywhere on the screen (dragging by either the header bar or empty shelf body) and remembers its custom position when toggled.
- **Cursor shake working as expected**: Converted `kdropshelf-shake` to a native KWin 6 JavaScript script (`contents/code/main.js`) using `workspace.cursorPosChanged`, `options.configChanged`, and `callDBus()` with snappier horizontal/vertical shake detection (`3` reversals within `500ms`, `40px` min travel) and automatic `kwinrc` startup sync.
- **Plain-text drag-out**: Pasted/dropped text snippets now drag out strictly as `text/plain` without creating temporary `.txt` files or attaching `text/uri-list` (while Quick Archive and KDE Connect still materialize on demand without affecting future drags).

### Added
- **Always appear next to mouse cursor**: Added a configurable **Placement** setting (enabled by default) that spawns the shelf `+24px` beside the cursor (flipping left near the right screen edge) via throttled KWin 6 cursor syncing.
- **One-click Copy for text items**: Replaced the **Open** action on text rows with a **Copy text** button (`edit-copy`) and enabled double-click-to-copy to the system clipboard.
- **Expanded Linux releases**: Added **Precompiled Binary Bundle** (`-bin.tar.gz`), **Universal Tarball** (`.tar.gz`), and **Ubuntu 25.04** (`.deb`) packages alongside Arch (`kdropshelf` & `kdropshelf-bin`), Fedora (`.rpm`), and Debian Trixie (`.deb`).

## [v0.1.0] - 2026-12-09

### Added
- Initial native **KDE Plasma 6 Wayland** release built with C++20, Qt 6, Kirigami 6, `LayerShellQt`, `KGlobalAccel`, `KWindowEffects`, `KStatusNotifierItem`, and KWin 6 scripting.
- Three summoning triggers (`Meta+Shift+D`, KWin 6 cursor-shake, `LayerShellQt` screen-edge hot-strip) plus Plasma system tray, CLI, D-Bus service, and Dolphin *"Send to KDropShelf"* service menu.
- Quick Actions: native Wayland `QDrag`, async `.tar.zst` / `.zip` Quick Archive, Copy Paths (`newline` / `quoted` / `uri`), Paste from Clipboard, and KDE Connect sharing.
