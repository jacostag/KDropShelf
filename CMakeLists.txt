cmake_minimum_required(VERSION 3.22)
project(KDropShelf VERSION 0.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ECM 6.0.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(CheckIPOSupported)
include(CTest)

find_package(Qt6 6.7 REQUIRED COMPONENTS
  Core
  Gui
  Widgets
  Qml
  Quick
  QuickControls2
  DBus
  Network
)

find_package(KF6 6.0 REQUIRED COMPONENTS
  CoreAddons
  GuiAddons
  I18n
  GlobalAccel
  Config
  WindowSystem
  StatusNotifierItem
)

find_package(LayerShellQt REQUIRED)

qt_standard_project_setup(REQUIRES 6.7)

add_library(kdropshelf_core STATIC
  src/AppSettings.h
  src/AppSettings.cpp
  src/AppSettingsPlatform.cpp
  src/ShelfModel.h
  src/ShelfModel.cpp
  src/ShelfModelDrag.cpp
  src/ThumbnailImageProvider.h
  src/ThumbnailImageProvider.cpp
  src/QrCode.h
  src/QrCode.cpp
  src/LanShareServer.h
  src/LanShareServer.cpp
  src/ActionEngine.h
  src/ActionEngine.cpp
  src/ActionEngineImages.cpp
  src/ActionEngineClipboard.cpp
  src/ActionEngineCustom.cpp
  src/ShelfController.h
  src/ShelfController.cpp
  src/ShelfControllerSession.cpp
  src/DBusService.h
  src/DBusService.cpp
  src/CliHandler.h
  src/CliHandler.cpp
  src/TrayManager.h
  src/TrayManager.cpp
  src/UpdateChecker.h
  src/UpdateChecker.cpp
)

target_compile_definitions(kdropshelf_core PUBLIC
  KDROPSHELF_VERSION="${PROJECT_VERSION}"
  $<$<CONFIG:Release>:QT_NO_DEBUG_OUTPUT;QT_NO_INFO_OUTPUT>
)

target_include_directories(kdropshelf_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(kdropshelf_core PUBLIC
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  Qt6::Qml
  Qt6::Quick
  Qt6::QuickControls2
  Qt6::DBus
  Qt6::Network
  KF6::CoreAddons
  KF6::GuiAddons
  KF6::I18n
  KF6::GlobalAccel
  KF6::ConfigCore
  KF6::WindowSystem
  KF6::StatusNotifierItem
  LayerShellQt::Interface
)

qt_add_qml_module(kdropshelf_core
  URI KDropShelf
  VERSION 1.0
  NO_PLUGIN
  OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/KDropShelf
  QML_FILES
    src/qml/ShelfWindow.qml
    src/qml/ShelfHeaderBar.qml
    src/qml/ShelfDeckView.qml
    src/qml/ShelfActionBar.qml
    src/qml/OnboardingCardOverlay.qml
    src/qml/SnippetEditorOverlay.qml
    src/qml/BatchRenameOverlay.qml
    src/qml/LanShareOverlay.qml
    src/qml/QuickLookOverlay.qml
    src/qml/EdgeTriggerWindow.qml
    src/qml/SettingsWindow.qml
    src/qml/ItemDelegate.qml
)

qt_add_resources(kdropshelf_core "tray_icons"
  PREFIX "/icons"
  BASE "assets/icons"
  FILES
    assets/icons/breeze/status/22/kdropshelf-tray-active.svg
    assets/icons/breeze/status/22/kdropshelf-tray-idle.svg
    assets/icons/breeze-dark/status/22/kdropshelf-tray-active.svg
    assets/icons/breeze-dark/status/22/kdropshelf-tray-idle.svg
    assets/icons/hicolor/scalable/apps/kdropshelf.svg
)

qt_add_executable(kdropshelf
  src/main.cpp
)

target_link_libraries(kdropshelf PRIVATE
  kdropshelf_core
)

option(KDROPSHELF_ENABLE_LTO "Enable Link-Time Optimization for Release builds" ON)
check_ipo_supported(RESULT kdropshelf_ipo_supported OUTPUT kdropshelf_ipo_error)
if(KDROPSHELF_ENABLE_LTO AND kdropshelf_ipo_supported)
  set_property(TARGET kdropshelf_core kdropshelf PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
endif()

set(INSTALL_BINDIR "${CMAKE_INSTALL_FULL_BINDIR}")
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/packaging/kdropshelf.service.in
  ${CMAKE_CURRENT_BINARY_DIR}/kdropshelf.service
  @ONLY
)

install(TARGETS kdropshelf ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/kdropshelf.service
  DESTINATION ${KDE_INSTALL_SYSTEMDUSERUNITDIR}
)
install(FILES packaging/org.kde.kdropshelf.desktop
  DESTINATION ${KDE_INSTALL_APPDIR}
)
install(FILES packaging/org.kde.kdropshelf.metainfo.xml
  DESTINATION ${KDE_INSTALL_METAINFODIR}
)
install(FILES packaging/kdropshelf-servicemenu.desktop
  DESTINATION ${KDE_INSTALL_DATADIR}/kio/servicemenus
)
install(DIRECTORY kwin/kdropshelf-shake
  DESTINATION ${KDE_INSTALL_DATADIR}/kwin/scripts
)
install(DIRECTORY plasmoid/org.kde.kdropshelf.applet
  DESTINATION ${KDE_INSTALL_DATADIR}/plasma/plasmoids
)
install(DIRECTORY assets/icons/
  DESTINATION ${KDE_INSTALL_ICONDIR}
)

if(BUILD_TESTING)
  find_package(Qt6 6.7 REQUIRED COMPONENTS Test)
  add_subdirectory(tests)
endif()
