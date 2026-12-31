# Proposal

## Why

Several core UI and C++ source files have grown past 1,000 lines (`src/qml/ShelfWindow.qml` at 1,883 lines, `src/ActionEngine.cpp` at 1,552 lines, `src/ShelfController.cpp` at 1,219 lines, `src/ShelfModel.cpp` at 1,057 lines, and `src/AppSettings.cpp` at 1,014 lines). Splitting them along natural domain boundaries will improve readability, reduce merge conflicts, speed up incremental compilation, and make individual subsystems easier to unit-test in isolation.

## What Changes

- Split `src/qml/ShelfWindow.qml` into focused QML components registered in the `KDropShelf` QML module (header/title bar, stacked deck view, expanded list + context menu, bottom action bar, and modal/inline overlays such as Quick Look, Batch Rename, Image Tools, and LAN QR Share).
- Split `src/ActionEngine.cpp` into cohesive helper translation units (e.g., archive/file actions, image/PDF transforms, clipboard watch/paste, KDE Connect & custom actions) while preserving the public `ActionEngine` QML/C++ API.
- Extract cohesive sub-responsibilities from `src/ShelfController.cpp` (session persistence & window geometry clamping) and `src/ShelfModel.cpp` (item materialization / drag MIME building) where seams are clean.
- Partition `src/AppSettings.cpp` into focused sections or helper modules (e.g., KWin sync & autostart management vs. settings persistence) without altering `kdropshelfrc` keys or `Q_PROPERTY` contracts.
- **No behavior changes**: pure internal structural refactor (`skip_specs: true`).

## Capabilities

### New Capabilities
- None (pure internal refactor).

### Modified Capabilities
- None (all user-facing behavior, QML bindings, KConfig keys, CLI flags, and D-Bus interfaces remain strictly unchanged).

## Impact

- Affected files: `CMakeLists.txt`, `src/qml/ShelfWindow.qml` (+ new QML components under `src/qml/`), `src/ActionEngine.{h,cpp}`, `src/ShelfController.{h,cpp}`, `src/ShelfModel.{h,cpp}`, `src/AppSettings.{h,cpp}`, and existing unit/QML smoke tests.
- No public API, CLI, D-Bus, packaging, or `kdropshelfrc` schema changes.
