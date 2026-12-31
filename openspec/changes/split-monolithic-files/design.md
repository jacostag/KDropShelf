# Design

## Context

See `proposal.md` for motivation. All 5 target files (`src/qml/ShelfWindow.qml`, `src/ActionEngine.cpp`, `src/ShelfController.cpp`, `src/ShelfModel.cpp`, `src/AppSettings.cpp`) sit inside `kdropshelf_core` and are exercised by existing `ctest` suites, `qmllint`, and `test_qml_smoke`.

## Goals / Non-Goals

**Goals:**
- Break each >1,000-line source file into small, single-responsibility units (<400–500 lines each) along natural feature seams.
- Preserve every public QML context property, `Q_PROPERTY`, `Q_INVOKABLE`, D-Bus method, CLI flag, and `kdropshelfrc` key unchanged.
- Keep `ShelfWindow.qml`'s lazy `Loader` memory behavior intact so hidden overlays remain unloaded.

**Non-Goals:**
- Redesigning UI visuals, changing QML control hierarchy behavior, or altering public C++/D-Bus APIs.
- Introducing new third-party dependencies or splitting `kdropshelf_core` into multiple CMake libraries.

## Decisions

1. **QML split via `qt_add_qml_module(kdropshelf_core ...)` components**
   - Extract self-contained QML components under `src/qml/` (e.g., `ShelfHeaderBar.qml`, `ShelfDeckView.qml`, `ShelfActionBar.qml`, `QuickLookOverlay.qml`, `BatchRenameOverlay.qml`, `LanShareOverlay.qml`) and register them in `CMakeLists.txt`.
   - Pass explicit required/bound properties rather than relying on implicit dynamic scope lookup so `qmllint` stays clean.
   - *Alternative*: splitting via JS files only — rejected because the bulk of `ShelfWindow.qml` is declarative UI and overlay loaders.

2. **C++ split via sibling `.cpp` / internal helper units**
   - Split `ActionEngine.cpp` into focused translation units (e.g., `ActionEngineImages.cpp`, `ActionEngineCustom.cpp`, `ActionEngineClipboard.cpp`, or pure helper classes) while keeping `ActionEngine.h` as the single QML facade.
   - Split `ShelfController.cpp` (session persistence vs. window/geometry orchestration), `ShelfModel.cpp` (drag MIME & temp materialization), and `AppSettings.cpp` (KWin sync & autostart helpers) incrementally—one file per commit/PR—so regressions are easy to bisect.

## Risks / Trade-offs

- **QML implicit-context regressions** → Run `qmllint -I build` and `test_qml_smoke` after each extracted QML component.
- **Hidden overlay memory regression** → Keep overlays behind `Loader { active: ... }` so `test_qml_smoke` and idle RSS stay unchanged.
- **Large diff churn** → Split one monolith per PR/commit rather than all five at once.
