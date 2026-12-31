# Changelog

All notable changes to **KDropShelf** are documented in this file.

## [v0.4.1] - 2026-12-31

- **Window-teardown stability fix**: Fixed a subtle undefined-behavior bug when closing shelf windows where visibility signals could access a tearing-down window.
- **AppStream metadata & synced addon versions**: Added `org.kde.kdropshelf.metainfo.xml` for better Linux software center integration and synced the Plasma 6 panel widget and KWin 6 cursor-shake script metadata versions with the app release.
- **Hardened & streamlined Linux releases**: Release packages now run automated container install verification (`pacman`, `apt`, `dnf`), drop the duplicate `.tar.gz` archive, and include expanded CLI, live D-Bus IPC, tray, thumbnail, and sanitizer test coverage.

## [v0.4.0] - 2026-12-29

- **Expanded IPC & CLI controls**: Added a new Session D-Bus `/Control` (`org.kde.kdropshelf.Control`) interface with multi-shelf targeting, item listing/removal/undo, pinning, trigger pause, and `ReloadConfig()`, while keeping `/Shelf` unchanged for backwards compatibility.
- **CLI subcommands**: Added `toggle`, `show`, `hide`, `add`, `add-text`, `list`, `remove`, `clear`, `undo`, `pin`, `pause`, `shelves`, `status`, `new-shelf`, and `reload-config` with `--shelf <id>` and `--json` support. Existing `--flags` continue to work, and subcommands fail fast if KDropShelf is not running or IPC is disabled.
- **IPC toggle & warning**: Added an **Enable D-Bus IPC and CLI control** checkbox in Settings with an inline warning that disabling it unregisters `org.kde.kdropshelf` (stopping KWin cursor triggers, the Plasma widget, and CLI/D-Bus commands until re-enabled).

## [v0.3.0] - 2026-12-29

- **Per-file custom actions**: Each custom action is now saved in its own JSON file under `~/.config/kdropshelf/actions/` with automatic hot-reload and an **Open Folder** button in Settings.
- **Safer, richer custom commands**: Added an icon picker, output behavior options (`auto`, `copy`, `notify`, `none`), regex file matching, `$KDROPSHELF_FILE` / `$KDROPSHELF_FILES` environment variables, a 30-second command timeout, and an expandable **Test** panel in Settings.
- **Broader packaging & docs**: Added automated AppImage, Nix flake, and AUR packaging workflows, along with updated guides for XDG Autostart, CLI/D-Bus, custom actions, and keybindings.

## [v0.2.0] - 2026-12-27

- **Real thumbnails in the stacked deck**: Staged items now show real image thumbnails and file icons right on the fanned cards, and a single-item shelf shows its name. Click anywhere on the deck to expand the list.
- **Cleaner bottom action bar**: Secondary tools now live in a single `⋯` menu alongside a clear **Copy / Move** toggle pill, eliminating duplicate icons and crowding.
- **Roomier list rows & right-click menu**: Inline row buttons appear on hover or selection so filenames stay readable. Right-click any item for Quick Look, Open/Copy, Show in Folder, Edit, Image Tools, or Remove.
- **Add Files & New Note right from the shelf**: Start a note or pick files directly from the empty shelf, with clearer drop feedback when dragging onto a shelf that already has items.
- **Upgraded Plasma panel widget & paused indicator**: The panel widget now uses the custom KDropShelf icon, shows staged item count and paused state, and handles dragged plain text properly. Opening a shelf while triggers are paused shows a subtle banner with one-click **Resume**.
- **Smoother edge trigger & self-healing autostart**: Hovering the screen-edge hot-strip now animates a progress glow, and autostart automatically repairs stale binary paths when you upgrade or move the app.

## [v0.1.5] - 2026-12-14

- **Much lower memory usage**: KDropShelf now uses roughly 70% less RAM during everyday desktop use.
- **Pause triggers from the system tray**: Left-click the tray icon (or use its right-click menu) to temporarily pause or resume triggers, with a grayed-out icon while paused.
- **Check for updates in Settings**: Check GitHub for newer releases right from Settings and open the latest download page in one click.
- **Reliable autostart at login**: Autostart now works out of the box on KDE Plasma without requiring manual systemd setup.
- **Reliable Wayland clipboard capture**: Clipboard watch and `Meta+Shift+V` now work immediately on your first copy, including images and files.
- **One-click KDE Connect auto-send**: When set to auto-send in Settings, left-clicking Share sends straight to your first connected device (right-click still opens the full menu).

## [v0.1.4] - 2026-12-10

### Added
- **Combine Images to PDF (`QPdfWriter`)**: Zero-dependency **Combine Images to PDF** / **Export Image as PDF** action inside **Image Tools**, generating auto-oriented US Letter pages (Portrait/Landscape per image, 12 mm margins, smooth aspect-fit) in temporary staging and replacing the combined image item(s) in-place.
- **Multi-Select in Expanded List**: Full `Ctrl+Click`, `Shift+Click`, and `Ctrl+A` multi-selection with a compact `"N of M selected"` pill (`All` / `×` / `Esc` to deselect) so drag-out, Quick Archive, Copy Paths, LAN HTTP Share, KDE Connect, Image/PDF tools, and Custom Actions operate strictly on the selected subset.
- **1-Step Undo Clear & Remove (`Ctrl+Z` + Toast)**: Destructive **Clear Shelf** and **Remove** actions preserve temporary staged files safely in a 1-step in-memory undo snapshot, restorable via `Ctrl+Z` or the inline **Undo** button inside the 6-second toast banner.
- **First-Run Onboarding Tip**: Dismissible one-time welcome card inside the empty primary shelf highlighting `Meta+Shift+D`/`Meta+Shift+V`, cursor shake, screen-edge hot-strip, and the Plasma 6 panel widget, with **Settings…** and **Got it** buttons (auto-dismissing on first drop).
- **Custom App Icon & Light/Dark Tray Icons**: Designed a custom Breeze/Plasma 6 scalable SVG app icon (`kdropshelf.svg`) and custom 22px Breeze Light & Dark system tray icons (`kdropshelf-tray-active` with Plasma blue status dot vs. muted `kdropshelf-tray-idle`) installed across all packages with embedded `qrc:` fallback.
- **10-Second Adaptive Demo GIFs & Framed Light/Dark Screenshots**: Added adaptive Light/Dark `<picture>` hero demo GIFs (`demo.gif` / `demo_dark.gif`) and framed showcase Light/Dark screenshots in `README.md`.
- **CI Automated Test Workflow & `GPL-3.0-or-later` License**: Added `.github/workflows/ci.yml` (`ctest` + offscreen `--smoke-test` on PRs/branches), added `--smoke-test` to `release.yml`, and added the verbatim GNU `GPL-3.0-or-later` `LICENSE` file.

## [v0.1.3] - 2026-12-09

### Added
- **Unlimited Custom Actions with Enable Checkboxes**: Add, edit, enable/disable, or remove as many custom shell actions as desired in **Settings → Custom Actions**, pre-populated with 4 disabled starter examples (`Upload to 0x0.st`, `Optimize Images`, `Open in Kate`, `Copy SHA-256`) and automatic migration of any legacy single custom action.
- **Dedicated Custom Actions Shelf Menu**: A terminal icon button in the shelf's bottom action bar (automatically hidden when zero actions are enabled) opens a popup menu listing all enabled custom actions by name.

### Changed
- **Tabbed Settings Window**: Reorganized **KDropShelf Settings** into 4 independently scrollable topic tabs (**General & Shelf**, **Triggers**, **Quick Actions**, **Custom Actions**).

## [v0.1.2] - 2026-12-09

### Added
- **Multi-Shelf Support (Named Independent Shelves)**: Spawn additional independent floating `LayerShellQt` shelves via the `+` header button, tray menu, `--new-shelf`, or D-Bus `NewShelf`; double-click any shelf title to rename it inline; unified `Toggle` hides and restores all visible shelves together.
- **Drag-Out Modes (Copy vs. Move + Auto-Clear)**: Configurable default drag action (`Copy` or `Move`) with an icon-only bottom-bar toggle, `Shift`-modifier flip during drag, optional **Auto-clear after drag-out**, and automatic removal of moved items on `Qt::MoveAction`.
- **Inline Text Snippet Editor & Save as File**: Per-row edit button (`document-edit`) opens an inline multi-line editor inside the shelf with one-click **Save**, **Save .txt**, and **Save .md** (stages the saved file right alongside the snippet).
- **Quick Image Actions**: Zero-dependency Qt 6 `QImageReader`/`QImageWriter` actions to convert staged images to **PNG**, **JPEG**, or **WebP**, **Shrink for Chat** (max 1600px), or **Strip EXIF metadata** per-row or in batch (non-destructive copies in the shelf's staging folder).
- **Batch Rename**: Non-destructive inline batch rename panel with live preview, prefix, suffix, sequential numbering, and clean-filename normalization.
- **Temporary LAN HTTP Share with QR Code**: One-click ephemeral `QTcpServer` with a random 8-character URL token (`/s/<token>/`) and built-in pure-C++ scannable QR code so phones/laptops on the same Wi-Fi can download staged files; auto-stops on clear or close.
- **Custom Action Hook**: Configurable shell command in Settings (`%F` = all shell-quoted paths, `%f` = first path) triggered from the shelf's **Share** menu, with automatic clipboard copy when stdout returns an `http(s)://` URL.
- **Optional Session Persistence**: Opt-in **Restore shelves and staged items across restarts** toggle in Settings (off by default) storing shelves and temp blobs in `$XDG_STATE_HOME/kdropshelf/` and purging immediately when disabled.
- **Full Keyboard Navigation & Shortcuts**: `Ctrl+V` paste, `Ctrl+C` copy selected/all, `Up`/`Down` list navigation with selection highlight, `Enter` activate/expand, `Delete` remove (`Ctrl+Shift+Delete` clear all), `Tab`/`Ctrl+L` toggle list, `Ctrl+N` new shelf, `Space` Quick Look, and `Esc` dismiss/hide.
- **Plasma 6 Panel Widget (Plasmoid), Clipboard Watch & Global Paste Hotkey**: Pure-QML Plasma 6 panel applet (`org.kde.kdropshelf.applet`) with click-to-toggle, direct drag-and-drop staging onto the panel icon, and quick actions; global `Meta+Shift+V` hotkey; opt-in **Clipboard watch** (`autoSummonOnClipboard`) observing `QClipboard` + Klipper D-Bus; `--paste` and `--clear` CLI flags.
- **Quick Inline Preview (Spacebar / Quick Look)**: Press `Space` or click the per-row `quickview` button to inspect staged images (`W × H`), text snippets & text/code files (up to 64 KiB), PDFs (Page 1 via `pdftoppm`), or file/folder/URL metadata right inside the shelf with `Left`/`Right` stepping.
- **Autostart at Login in Settings**: Live-synced **General → Autostart** toggle managing `kdropshelf.service` via `systemctl --user enable/disable` when installed (cleaning up stale XDG entries to prevent double-launch) with `~/.config/autostart/org.kde.kdropshelf.desktop` fallback; preserved across **Reset Defaults**.

### Fixed
- **Spacebar Quick Look focus reliability**: Bound `Space` via a window-level `Shortcut` (yielding only to inline text inputs) and restored card focus on window show/activate so clicked `ToolButton`s never steal `Space`.
- **Wayland clipboard watch deduplication & live refresh**: Deduplicated stale background `QClipboard` values with Klipper `getClipboardContents` fallback and forced surface updates on visible shelves whenever items are staged.
- **LAN Share overlay layout**: Increased `ShelfWindow` height for the LAN Share QR panel with dynamic toast headroom so **Copy URL** and **Stop Share** never overlap notifications.
- **Icon-only Copy/Move toggle**: Kept the bottom-bar Copy/Move drag-out toggle compact and icon-only.
- **Debian/Ubuntu `.deb` runtime dependencies**: Added `libqt6network6` to `DEBIAN/control` for the new `Qt6::Network` LAN HTTP Share server.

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

[v0.4.1]: https://github.com/jacostag/KDropShelf/compare/v0.4.0...v0.4.1
[v0.4.0]: https://github.com/jacostag/KDropShelf/compare/v0.3.0...v0.4.0
[v0.3.0]: https://github.com/jacostag/KDropShelf/compare/v0.2.0...v0.3.0
[v0.2.0]: https://github.com/jacostag/KDropShelf/compare/v0.1.5...v0.2.0
[v0.1.5]: https://github.com/jacostag/KDropShelf/compare/v0.1.4...v0.1.5
[v0.1.4]: https://github.com/jacostag/KDropShelf/compare/v0.1.3...v0.1.4
[v0.1.3]: https://github.com/jacostag/KDropShelf/compare/v0.1.2...v0.1.3
[v0.1.2]: https://github.com/jacostag/KDropShelf/compare/v0.1.1...v0.1.2
[v0.1.1]: https://github.com/jacostag/KDropShelf/compare/v0.1.0...v0.1.1
[v0.1.0]: https://github.com/jacostag/KDropShelf/releases/tag/v0.1.0
