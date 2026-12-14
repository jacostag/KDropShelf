#include "ActionEngine.h"
#include "AppSettings.h"
#include "DBusService.h"
#include "ShelfController.h"
#include "ShelfModel.h"
#include "ThumbnailImageProvider.h"
#include "TrayManager.h"
#include "UpdateChecker.h"

#include <KAboutData>
#include <KGlobalAccel>
#include <KLocalizedString>
#include <KSystemClipboard>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTimer>
#include <memory>

namespace {

bool forwardToRunningInstance(const QCommandLineParser &parser,
                              const QCommandLineOption &toggleOpt,
                              const QCommandLineOption &showOpt,
                              const QCommandLineOption &hideOpt,
                              const QCommandLineOption &summonOpt,
                              const QCommandLineOption &addOpt,
                              const QCommandLineOption &pasteOpt,
                              const QCommandLineOption &clearOpt,
                              const QCommandLineOption &newShelfOpt,
                              const QCommandLineOption &settingsOpt) {
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected() || !bus.interface()->isServiceRegistered(QString::fromLatin1(DBusService::ServiceName))) {
    return false;
  }

  QDBusInterface iface(
    QString::fromLatin1(DBusService::ServiceName),
    QString::fromLatin1(DBusService::ObjectPath),
    QString::fromLatin1(DBusService::InterfaceName),
    bus
  );

  if (!iface.isValid()) {
    return false;
  }

  if (parser.isSet(addOpt) || !parser.positionalArguments().isEmpty()) {
    QStringList uris = parser.values(addOpt);
    uris.append(parser.positionalArguments());
    iface.call(QStringLiteral("AddUris"), uris);
  } else if (parser.isSet(summonOpt)) {
    const QStringList parts = parser.value(summonOpt).split(QLatin1Char(','));
    if (parts.size() == 2) {
      iface.call(QStringLiteral("SummonAt"), parts.at(0).toInt(), parts.at(1).toInt());
    } else {
      iface.call(QStringLiteral("Show"));
    }
  } else if (parser.isSet(showOpt)) {
    iface.call(QStringLiteral("Show"));
  } else if (parser.isSet(hideOpt)) {
    iface.call(QStringLiteral("Hide"));
  } else if (parser.isSet(pasteOpt)) {
    iface.call(QStringLiteral("PasteClipboard"));
  } else if (parser.isSet(clearOpt)) {
    iface.call(QStringLiteral("Clear"));
  } else if (parser.isSet(newShelfOpt)) {
    iface.call(QStringLiteral("NewShelf"), parser.value(newShelfOpt));
  } else if (parser.isSet(settingsOpt)) {
    iface.call(QStringLiteral("OpenSettings"));
  } else if (parser.isSet(toggleOpt)) {
    iface.call(QStringLiteral("Toggle"));
  } else {
    iface.call(QStringLiteral("Toggle"));
  }

  return true;
}

} // namespace

int main(int argc, char *argv[]) {
  if (qEnvironmentVariableIsEmpty("QSG_RHI_BACKEND") && qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND")) {
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
  }

  QApplication app(argc, argv);
  app.setQuitOnLastWindowClosed(false);

  KLocalizedString::setApplicationDomain(QByteArrayLiteral("kdropshelf"));
  KAboutData aboutData(
    QStringLiteral("kdropshelf"),
    i18n("KDropShelf"),
    QStringLiteral(KDROPSHELF_VERSION),
    i18n("Dropover-style floating drag-and-drop shelf for KDE Plasma 6 Wayland"),
    KAboutLicense::GPL_V3
  );
  KAboutData::setApplicationData(aboutData);
  QGuiApplication::setDesktopFileName(QStringLiteral("org.kde.kdropshelf"));
  app.setWindowIcon(QIcon::fromTheme(
    QStringLiteral("kdropshelf"),
    QIcon(QStringLiteral(":/icons/hicolor/scalable/apps/kdropshelf.svg"))
  ));

  if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
    QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
  }

  QCommandLineParser parser;
  aboutData.setupCommandLine(&parser);

  const QCommandLineOption toggleOpt(QStringLiteral("toggle"), i18n("Toggle the floating shelf"));
  const QCommandLineOption showOpt(QStringLiteral("show"), i18n("Show the floating shelf"));
  const QCommandLineOption hideOpt(QStringLiteral("hide"), i18n("Hide the floating shelf"));
  const QCommandLineOption summonOpt(QStringLiteral("summon"), i18n("Summon shelf at X,Y coordinates"), QStringLiteral("x,y"));
  const QCommandLineOption addOpt(QStringLiteral("add"), i18n("Add file path or URI to the shelf"), QStringLiteral("uri"));
  const QCommandLineOption pasteOpt(QStringLiteral("paste"), i18n("Paste clipboard into the shelf and show it"));
  const QCommandLineOption clearOpt(QStringLiteral("clear"), i18n("Clear all staged items from the primary shelf"));
  const QCommandLineOption newShelfOpt(QStringLiteral("new-shelf"), i18n("Spawn an additional floating shelf with optional title"), QStringLiteral("title"));
  const QCommandLineOption settingsOpt(QStringLiteral("settings"), i18n("Open KDropShelf settings"));
  const QCommandLineOption smokeExitOpt(QStringLiteral("smoke-test"), i18n("Load QML windows and exit immediately (for CI/testing)"));

  parser.addOption(toggleOpt);
  parser.addOption(showOpt);
  parser.addOption(hideOpt);
  parser.addOption(summonOpt);
  parser.addOption(addOpt);
  parser.addOption(pasteOpt);
  parser.addOption(clearOpt);
  parser.addOption(newShelfOpt);
  parser.addOption(settingsOpt);
  parser.addOption(smokeExitOpt);
  parser.addPositionalArgument(QStringLiteral("uris"), i18n("Optional files or URIs to add"), QStringLiteral("[uris...]"));

  parser.process(app);
  aboutData.processCommandLine(&parser);

  if (!parser.isSet(smokeExitOpt)
      && forwardToRunningInstance(parser, toggleOpt, showOpt, hideOpt, summonOpt, addOpt, pasteOpt, clearOpt, newShelfOpt, settingsOpt)) {
    return 0;
  }

  AppSettings settings;
  ShelfModel model;
  ActionEngine actions(&model, &settings);
  UpdateChecker updateChecker;
  // Declare engine before controller so owned QML windows are destroyed before the engine.
  std::unique_ptr<QQmlApplicationEngine> engine;
  ShelfController controller(&settings, &model);
  controller.setQmlEngineFactory([&engine, &settings, &model, &actions, &updateChecker, &controller]() -> QQmlApplicationEngine * {
    if (!engine) {
      engine = std::make_unique<QQmlApplicationEngine>();
      auto *thumbProvider = new ThumbnailImageProvider(&model);
      engine->addImageProvider(QStringLiteral("shelfthumb"), thumbProvider);
      controller.setThumbnailProvider(thumbProvider);
      engine->rootContext()->setContextProperty(QStringLiteral("appSettings"), &settings);
      engine->rootContext()->setContextProperty(QStringLiteral("shelfModel"), &model);
      engine->rootContext()->setContextProperty(QStringLiteral("actionEngine"), &actions);
      engine->rootContext()->setContextProperty(QStringLiteral("updateChecker"), &updateChecker);
      engine->rootContext()->setContextProperty(QStringLiteral("shelfController"), &controller);
    }
    return engine.get();
  });

  QObject dbusHolder;
  DBusService dbusService(&controller, &model, &actions, &dbusHolder);
  if (!parser.isSet(smokeExitOpt)) {
    dbusService.registerOnSessionBus();
  }

  TrayManager tray(&controller, &model, &actions);

  auto *toggleAction = new QAction(i18n("Toggle Floating Shelf"), &app);
  toggleAction->setObjectName(QStringLiteral("toggle-shelf"));
  KGlobalAccel::setGlobalShortcut(toggleAction, QKeySequence(QStringLiteral("Meta+Shift+D")));
  QObject::connect(toggleAction, &QAction::triggered, &controller, [&controller, &settings]() {
    if (settings.enableGlobalShortcut() && !controller.triggersPaused()) {
      controller.toggleShelf();
    }
  });

  auto *pasteAction = new QAction(i18n("Send Clipboard to KDropShelf"), &app);
  pasteAction->setObjectName(QStringLiteral("paste-clipboard-to-shelf"));
  KGlobalAccel::setGlobalShortcut(pasteAction, QKeySequence(QStringLiteral("Meta+Shift+V")));
  QObject::connect(pasteAction, &QAction::triggered, &controller, [&controller, &actions, &settings]() {
    if (settings.enableGlobalShortcut() && !controller.triggersPaused()) {
      actions.pasteClipboard(false);
      controller.showShelf(true);
    }
  });

  QTimer clipboardDebounce;
  clipboardDebounce.setSingleShot(true);
  clipboardDebounce.setInterval(80);
  QObject::connect(&clipboardDebounce, &QTimer::timeout, &controller, [&controller, &actions, &settings]() {
    if (controller.triggersPaused()
        || !settings.autoSummonOnClipboard()
        || actions.isRecentInternalClipboardWrite()) {
      return;
    }
    if (actions.stageClipboardFromWatch() > 0) {
      controller.showShelf(false);
    }
  });

  bool clipboardWatchReady = false;
  if (!parser.isSet(smokeExitOpt)) {
    // Eagerly bind KSystemClipboard (Wayland data-control) at startup so background
    // clipboard reads (Meta+Shift+V) and auto-show work immediately on the first copy.
    KSystemClipboard *sysCb = KSystemClipboard::instance();
    actions.syncObservedClipboardKey();
    QTimer::singleShot(350, &app, [&actions, &clipboardWatchReady]() {
      actions.syncObservedClipboardKey();
      clipboardWatchReady = true;
    });
    QObject::connect(&settings, &AppSettings::autoSummonOnClipboardChanged, &actions, [&actions, &settings]() {
      if (settings.autoSummonOnClipboard()) {
        actions.syncObservedClipboardKey();
      }
    });
    QObject::connect(&controller, &ShelfController::triggersPausedChanged, &actions,
                     [&controller, &actions, &clipboardDebounce]() {
                       if (controller.triggersPaused()) {
                         clipboardDebounce.stop();
                       } else {
                         // Sync clipboard key on resume so items copied while paused don't unexpectedly pop up
                         actions.syncObservedClipboardKey();
                       }
                     });
    if (sysCb) {
      QObject::connect(sysCb, &KSystemClipboard::changed, &clipboardDebounce,
                       [&clipboardDebounce, &controller, &settings, &actions, &clipboardWatchReady](QClipboard::Mode mode) {
                         if (clipboardWatchReady
                             && !controller.triggersPaused()
                             && mode == QClipboard::Clipboard
                             && settings.autoSummonOnClipboard()
                             && !actions.isRecentInternalClipboardWrite()) {
                           clipboardDebounce.start();
                         }
                       });
    }
    if (QClipboard *cb = QGuiApplication::clipboard()) {
      QObject::connect(cb, &QClipboard::dataChanged, &clipboardDebounce,
                       [&clipboardDebounce, &controller, &settings, &actions, &clipboardWatchReady]() {
                         if (clipboardWatchReady
                             && !controller.triggersPaused()
                             && settings.autoSummonOnClipboard()
                             && !actions.isRecentInternalClipboardWrite()) {
                           clipboardDebounce.start();
                         }
                       });
    }
  }

  if (parser.isSet(smokeExitOpt)) {
    if (!controller.ensurePrimaryShelfWindow()
        || !controller.ensureEdgeWindow()
        || !controller.ensureSettingsWindow()) {
      return 1;
    }
    QTimer::singleShot(150, &app, &QCoreApplication::quit);
    return app.exec();
  }

  controller.syncEdgeWindow();
  controller.restoreSession();
  QObject::connect(&app, &QCoreApplication::aboutToQuit, &controller, &ShelfController::saveSession);

  if (parser.isSet(addOpt) || !parser.positionalArguments().isEmpty()) {
    QStringList uris = parser.values(addOpt);
    uris.append(parser.positionalArguments());
    model.addUriStrings(uris);
    controller.showShelf();
  } else if (parser.isSet(showOpt) || parser.isSet(toggleOpt)) {
    controller.showShelf();
  } else if (parser.isSet(pasteOpt)) {
    actions.pasteClipboard(false);
    controller.showShelf();
  } else if (parser.isSet(clearOpt)) {
    model.clear();
  } else if (parser.isSet(newShelfOpt)) {
    controller.createShelf(parser.value(newShelfOpt));
  } else if (parser.isSet(settingsOpt)) {
    controller.openSettings();
  }

  return app.exec();
}
