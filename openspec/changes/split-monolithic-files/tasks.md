# Tasks

## 1. Split `src/qml/ShelfWindow.qml` (1,883 lines)

- [x] 1.1 Extract overlays (`QuickLookOverlay.qml`, `BatchRenameOverlay.qml`, `LanShareOverlay.qml`, `ImageToolsOverlay.qml`) behind existing `Loader` seams, register in `CMakeLists.txt`, and verify `qmllint` + `test_qml_smoke` pass
- [x] 1.2 Extract `ShelfHeaderBar.qml`, `ShelfDeckView.qml`, and `ShelfActionBar.qml` with explicit property bindings and verify `qmllint` + `test_qml_smoke` pass

## 2. Split `src/ActionEngine.cpp` (1,552 lines)

- [x] 2.1 Move image/PDF conversion and batch rename logic into dedicated translation unit(s), update `CMakeLists.txt`, and verify `test_action_engine` passes
- [x] 2.2 Move clipboard watch/paste and custom action execution/persistence into dedicated translation unit(s) and verify `test_action_engine` passes

## 3. Split `src/ShelfController.cpp` (1,219 lines) & `src/ShelfModel.cpp` (1,057 lines)

- [x] 3.1 Extract session persistence (`session.json` + blob management) from `ShelfController.cpp` and verify `test_shelf_controller` passes
- [x] 3.2 Extract temp materialization and outbound MIME/drag helpers from `ShelfModel.cpp` and verify `test_shelf_model` passes

## 4. Split `src/AppSettings.cpp` (1,014 lines)

- [x] 4.1 Extract KWin script sync and XDG autostart management helpers from `AppSettings.cpp` without changing `kdropshelfrc` keys, and verify `test_shelf_controller` + `test_control_dbus` pass

## 5. Final Verification

- [x] 5.1 Run full `ctest --test-dir build --output-on-failure`, `qmllint`, and ASan/UBSan test build to confirm zero regressions

## Workflow follow-up

- Archive the change via `openspec-archive-change` once all splits are complete and verified.
