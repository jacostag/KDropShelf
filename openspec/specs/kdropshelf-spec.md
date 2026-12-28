# KDropShelf Specification (OpenSpec)

## 1. Overview
KDropShelf is a native KDE Plasma 6 Wayland floating drag-and-drop staging shelf inspired by macOS Dropover. It runs as a lightweight single-instance user daemon (`kdropshelf`) written in C++20, Qt 6, Kirigami 6, and `LayerShellQt`.

## 2. Functional Requirements

### 2.1 Summoning Triggers & Presence
- **Global Shortcuts (`KGlobalAccel`)**: Default `Meta+Shift+D` (toggle shelf) and `Meta+Shift+V` (send latest clipboard item via `KSystemClipboard` to shelf on the first press, then show and focus the shelf, notifying `"Already on shelf"` if already staged), editable in Plasma System Settings (`kcmshell6 kcm_keys`), toggleable in KDropShelf settings.
- **Opt-in Clipboard Watch**: Optional `autoSummonOnClipboard` setting (default `false`) observing `KSystemClipboard::changed(QClipboard::Clipboard)` (`KF6::GuiAddons` Wayland `data-control`, with `QClipboard` fallback) and a self-write loop guard to auto-stage all clipboard types (files, images, URLs, and text) on the first copy and reveal the shelf without stealing keyboard focus; removing/clearing an item allows re-copying it, while items already on the shelf are not duplicated.
- **Plasma 6 Panel Widget (`org.kde.kdropshelf.applet`)**: Pure-QML Plasmoid using the custom `kdropshelf` icon with click-to-toggle, direct drag-and-drop staging onto the panel icon (forwarding plain-text drops via `--add-text` instead of clipboard paste), a staged item-count badge + dimmed icon when triggers are paused (via lightweight D-Bus `StatusJson` polling), and a quick-actions popup.
- **KWin 6 Cursor-Shake Script**: Native KWin 6 JavaScript script (`kdropshelf-shake`, `contents/code/main.js`) observing `workspace.cursorPosChanged`, requiring configurable horizontal or vertical direction reversals (`reversals`, default 3) within a sliding time window (`windowMs`, default 500ms) and minimum travel per leg (`minDistancePx`, default 40px), invoking Session D-Bus `SummonAt(x, y)` and throttled `UpdateCursorPos(x, y)`.
- **LayerShellQt Screen-Edge Hot-Strip**: Thin transparent `LayerOverlay` strip anchored to `right`, `left`, or `top` (`edgeStripWidthPx`, default 10px, `exclusiveZone = -1`) with a QML `DropArea`, configurable hover dwell timer (`edgeHoverDwellMs`, default 260ms), and animated dwell fill progress glow.
- **System Tray (`KStatusNotifierItem`)**: Native Plasma tray icon with custom Light/Dark 22px Breeze SVGs reflecting temporary trigger pause state regardless of shelf visibility (`kdropshelf-tray-active` regular icon when triggers are enabled; muted grayed-out `kdropshelf-tray-idle` when triggers are temporarily disabled). Left-click toggles temporary trigger disable (session-only, always starts enabled on restart), middle-click toggles the shelf window, and right-click menu provides *Disable Triggers Temporarily* / *Enable Triggers*, *Toggle Shelf*, *New Shelf*, *Paste from Clipboard*, *Clear Shelf*, *Settings…*, and *Quit*. Pausing triggers suspends Cursor Shake, Screen-Edge Hot-Strip, Clipboard Watch, and global shortcuts (`Meta+Shift+D`, `Meta+Shift+V`) while keeping manual tray/Dolphin/CLI actions working.
- **CLI & Dolphin Integration**: `kdropshelf --add <files...>`, `--add-text <text>`, `--toggle`, `--show`, `--hide`, `--summon X,Y`, `--settings` forward to the running daemon via D-Bus. Dolphin right-click service menu (`Send to KDropShelf`) invokes `kdropshelf --add %F`.
- **Autostart at Login**: Settings exposes a live-synced Autostart toggle managing standard XDG Autostart (`~/.config/autostart/org.kde.kdropshelf.desktop`, `Icon=kdropshelf`, `X-KDE-autostart-phase=2`) by default with no systemd requirement, disabling any legacy `kdropshelf.service` user unit to prevent double-launch; preserved across Reset Defaults. If autostart is enabled and `Exec=` points to a missing or superseded binary path, startup self-heals `Exec=` to the running executable. An optional cycle-free `kdropshelf.service` user unit (`WantedBy=graphical-session.target`) remains available for manual systemd setups.
- **Manual Update Check**: Settings (`General & Shelf` -> `General`) displays the running version (`v<PROJECT_VERSION>`) with a **Check Now** button that queries GitHub Releases (`/repos/jacostag/KDropShelf/releases/latest`) on demand using a lazy ephemeral `QNetworkAccessManager` (zero startup traffic or idle memory). Displays an inline status banner: "Up to date" and error messages auto-dismiss after 5 seconds; when a newer version is found, the banner and an **Open Latest Release** button remain visible until dismissed or Settings closes.

### 2.2 Shelf Window Behavior
- Supports multiple independent floating `LayerShellQt` shelf windows (`LayerOverlay`, `AnchorTop | AnchorLeft`, `KeyboardInteractivityOnDemand`, `exclusiveZone = -1`), spawned via the `+` header button, tray menu, or `--new-shelf` / D-Bus `NewShelf`.
- Each shelf has its own `ShelfModel`, `ActionEngine`, editable inline title, and independent drag repositioning; closing (`X`) the primary shelf hides it while closing a secondary shelf destroys it and cleans up its temp files; `Toggle` hides/restores all visible shelves together.
- Multi-monitor clamping: coordinates are clamped to the target `QScreen::availableGeometry()` so the shelf never spawns off-screen.
- Configurable **Always appear next to mouse cursor** placement (default enabled): spawns `+24px` to the right of the cursor (automatically flipping left near the right screen edge) using KWin 6 cursor coordinates synced over D-Bus; when disabled, restores the last dragged position.
- Freely repositionable by dragging its header bar (or empty drop area when no items are staged) with frame-synced `LayerShellQt::Window::setMargins` + surface commits; remembers its custom position when hiding and re-showing via shortcut or tray.
- Pinnable (disables auto-hide) and optional auto-hide after outbound drag completes.
- Native Breeze/Kirigami 6 styling with frosted translucency and KWin blur-behind (`KWindowEffects::enableBlurBehind`), compact stacked-card deck view showing real thumbnails/icons on the top 3 fanned cards (plus single-item filename/snippet preview and non-drag single-click to expand), expandable item list with hover/selection-revealed inline actions and a full right-click context menu (`Quick Look`, `Open`/`Copy`, `Show in Folder`, `Edit`/`Image Tools`, `Copy Path`, `Remove`), translucent `"Drop to add"` feedback over non-empty shelves during drag, a subtle `"Triggers paused"` banner with a one-click **Resume** button when opened while paused, compact Empty State `"Add Files…"` and `"New Note"` buttons, and a dismissible one-time first-run onboarding card (`[General] OnboardingDismissed`) highlighting `Meta+Shift+D`, cursor shake, screen edge, and the Plasma 6 panel widget (auto-dismissing on first drop or "Got it").
- Bottom quick action bar presents primary icons (`Archive`, `Copy Paths`, `Paste`, `Share`), a single `⋯` Tools menu (`Image Tools`, `Batch Rename`, `Custom Actions`), a compact `Copy` / `Move` pill toggle, and `Clear`.
- Full keyboard navigation when focused (yielding to inline text inputs): `Ctrl+V` paste, `Ctrl+C` copy selected/all, `Ctrl+A` select all, `Ctrl+Z` undo last Clear/Remove, `Up`/`Down` list navigation with highlight, `Enter` activate/expand, `Delete` remove selected (`Ctrl+Shift+Delete` clear all), `Tab`/`Ctrl+L` toggle list, `Ctrl+N` new shelf, and `Esc` clear selection, dismiss overlay, or hide shelf.
- 1-step in-memory Undo for Clear Shelf and Remove item(s): preserves temporary staged files safely until restored via `Ctrl+Z` or the 6-second Undo toast button, or automatically expires and frees them after 60 seconds (or when overwritten/exited).
- Low-memory footprint defaults: Qt Quick software rendering (`QSGRendererInterface::Software` unless overridden via env), non-persistent scene graph/graphics on hidden windows, lazy `QQmlApplicationEngine` & QML window loading (`SettingsWindow` destroyed on close, `EdgeTriggerWindow` created only while enabled, `ShelfWindow` overlays instantiated via `Loader`), and bounded `sourceSize` image decoding for thumbnails (`64×64`) and Quick Look previews (`640×640`).
- Multi-select in Expanded List: `Ctrl+Click` toggles items, `Shift+Click` selects ranges, and a compact `"N selected"` pill shows active scope; when 1+ items are selected, dragging a selected row and bottom-bar actions (Archive, Copy Paths, LAN Share, KDE Connect, Image/PDF tools, Custom Actions) act strictly on the selected subset.

### 2.3 Item Staging & Lifecycle
- Ephemeral in-memory staging pad by default, with an optional **Restore shelves and staged items across restarts** (`persistSession`, default `false`) setting that saves all shelves and staged items (including temp blobs) to `$XDG_STATE_HOME/kdropshelf/session.json` + `blobs/` and purges them immediately when disabled.
- Accepts local files, directories, image files (with async thumbnails), raw dropped/pasted images (`QImage`), URLs, and plain text snippets.
- Deduplicates identical paths/URLs/text.
- Plain text snippets drag out strictly as `text/plain` without creating temporary files or attaching `text/uri-list`; web URLs drag out with both `text/uri-list` and `text/plain` without creating temporary files.
- Materializes raw clipboard images and on-demand Archive / KDE Connect exports for text/URL items into `$XDG_RUNTIME_DIR/kdropshelf/<pid>/` (fallback `QStandardPaths::TempLocation`) without altering subsequent drag-out MIME data, and removes that directory on exit.
- Outbound Wayland `QDrag` for entire stack or single item: dims shelf opacity to `0.35` during `QDrag::exec()` and never hides/destroys the surface synchronously mid-drag. Supports configurable Copy/Move default drag action (with a quick Copy/Move toggle in the shelf bottom bar and `Shift`-modifier flip during drag) and optional auto-clear after drag-out (plus automatic removal of moved items on `Qt::MoveAction`).

### 2.4 Quick Actions
- **Quick Archive**: Asynchronous `tar --zstd -cf` or `zip -r -j` via argument-vector `QProcess` (no shell interpolation); pushes resulting archive onto the shelf and notifies via toast.
- **Copy Paths**: Copies newline-separated, POSIX shell-quoted, or `file://` URI list to `KSystemClipboard` (with `QClipboard` fallback) while guarding against self-re-staging.
- **Paste Clipboard**: Ingests URLs/files (`text/uri-list`, `x-special/gnome-copied-files`), images (`image/*` / `QImage`), or text (`text/plain`) from `KSystemClipboard` (with `QClipboard` fallback) into the shelf without requiring prior window focus.
- **KDE Connect Share**: Discovers paired reachable devices via `kdeconnect-cli -a --id-name-only` and shares staged/materialized files via `kdeconnect-cli -d <id> --share <path>` (either via device picker popover or live-refreshed auto-send to the first reachable device when `kdeConnectMode == "auto-first"`, with right-click on the Share button always opening the full picker & LAN QR menu).
- **Open / Copy Item**: Opens local file or URL in default desktop application; activating a plain-text item (via its per-row Copy button or double-click) copies its `rawText` directly to `QClipboard` and shows a toast notification.
- **Edit & Save Text Snippets**: Text rows expose an inline multi-line editor inside the shelf window (`Save`, `Save .txt`, `Save .md`, `Cancel`); saving as `.txt` or `.md` writes a timestamped file into the configured output folder and stages it on the shelf alongside the original snippet.
- **Quick Image Actions**: Zero-dependency Qt 6 `QImageReader`/`QImageWriter`/`QPdfWriter` actions for staged images (Convert to PNG/JPEG/WebP, Shrink for Chat max 1600px, Strip EXIF metadata, Combine Images to PDF / Export Image as PDF on auto-oriented Letter pages) available per-row or in batch from the bottom bar; writes non-destructive processed copies into the shelf's ephemeral staging folder and replaces staged image items in-place.
- **Batch Rename**: Non-destructive inline batch rename panel (prefix, suffix, sequential numbering, filename normalization) creating renamed copies in the shelf's ephemeral staging folder without touching originals on disk.
- **Temporary LAN HTTP Share (QR Code)**: Ephemeral `QTcpServer` on an OS-assigned port with a random 8-character URL token (`/s/<token>/`), serving a mobile-friendly download page with a pure-C++ scannable QR code; auto-stops when the shelf clears or closes.
- **Custom Actions**: Unlimited user-defined shell commands in Settings (`%F` = shell-quoted all paths, `%f` = first path) with per-action enable checkboxes and 4 pre-populated disabled starter examples; a dedicated bottom-bar **Custom Actions** button (hidden when zero actions are enabled) opens a list of all enabled actions by name and executes asynchronously with automatic clipboard copy when stdout returns an `http(s)://` URL.
- **Quick Inline Preview (Quick Look)**: Press `Space` or click the per-row `quickview` button to inspect staged images (`W × H` + aspect-fit view), text snippets & text/code files (first 64 KiB), PDFs (Page 1 via `pdftoppm` when available), or file/folder/URL metadata right inside the shelf with `Left`/`Right` stepping and `Space`/`Esc` to close.

### 2.5 D-Bus Contract
- Service: `org.kde.kdropshelf`
- Object path: `/Shelf`
- Interface: `org.kde.kdropshelf.Shelf`
- Methods:
  - `SummonAt(int x, int y)`
  - `UpdateCursorPos(int x, int y)`
  - `Toggle()`
  - `Show()`
  - `Hide()`
  - `AddUris(QStringList uris)`
  - `AddText(QString text)`
  - `StatusJson()` → returns JSON `{"itemCount": int, "shelfCount": int, "triggersPaused": bool}`
  - `Clear()`
  - `PasteClipboard()`
  - `NewShelf(QString title)`
  - `OpenSettings()`

## 3. Acceptance Criteria
1. Project configures and compiles cleanly with CMake + Ninja against Qt 6.7+, KF6 6.12+, and LayerShellQt 6.3+.
2. All `Qt6::Test` unit tests (`ShelfModel`, `ShelfController`, `ActionEngine`, `UpdateChecker`) and the separate test-only offscreen QML smoke test (`test_qml_smoke`) pass via `ctest` without embedding any test or debug flags in the shipped `kdropshelf` binary.
3. Release packages build with `-DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF`, Release LTO, disabled Release debug/info log macros (`QT_NO_DEBUG_OUTPUT`, `QT_NO_INFO_OUTPUT`), and stripped binaries verified free of debug sections, symbol tables, and test hooks.
4. Linux packaging (Arch `PKGBUILD` / `-bin`, Fedora `.rpm`, Debian/Ubuntu `.deb`, tarballs) and plain-English `CHANGELOG.md` entries are complete and valid.
