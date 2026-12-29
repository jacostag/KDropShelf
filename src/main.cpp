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
#include <QDBusReply>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTextStream>
#include <QTimer>
#include <memory>

namespace {

bool isSubcommand(const QString &arg) {
  static const QStringList kCmds = {
    QStringLiteral("toggle"),
    QStringLiteral("show"),
    QStringLiteral("hide"),
    QStringLiteral("add"),
    QStringLiteral("add-text"),
    QStringLiteral("list"),
    QStringLiteral("remove"),
    QStringLiteral("clear"),
    QStringLiteral("undo"),
    QStringLiteral("pin"),
    QStringLiteral("pause"),
    QStringLiteral("shelves"),
    QStringLiteral("status"),
    QStringLiteral("new-shelf"),
    QStringLiteral("reload-config"),
  };
  return kCmds.contains(arg);
}

int runControlSubcommand(const QStringList &positional, int shelfId, bool asJson) {
  QTextStream err(stderr);
  QTextStream out(stdout);

  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected() || !bus.interface()->isServiceRegistered(QString::fromLatin1(DBusService::ServiceName))) {
    err << "kdropshelf: not running or IPC is disabled\n";
    return 1;
  }

  QDBusInterface iface(
    QString::fromLatin1(DBusService::ServiceName),
    QString::fromLatin1(ControlDBusService::ObjectPath),
    QString::fromLatin1(ControlDBusService::InterfaceName),
    bus
  );
  if (!iface.isValid()) {
    err << "kdropshelf: control D-Bus interface unavailable\n";
    return 1;
  }

  const QString cmd = positional.at(0);
  const QStringList args = positional.mid(1);

  if (cmd == QStringLiteral("toggle")) {
    iface.call(QStringLiteral("Toggle"), shelfId);
  } else if (cmd == QStringLiteral("show")) {
    iface.call(QStringLiteral("Show"), shelfId);
  } else if (cmd == QStringLiteral("hide")) {
    iface.call(QStringLiteral("Hide"), shelfId);
  } else if (cmd == QStringLiteral("add")) {
    if (args.isEmpty()) {
      err << "Usage: kdropshelf add <uri...> [--shelf <id>]\n";
      return 1;
    }
    const QDBusReply<int> reply = iface.call(QStringLiteral("AddUris"), shelfId, args);
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
  } else if (cmd == QStringLiteral("add-text")) {
    if (args.isEmpty()) {
      err << "Usage: kdropshelf add-text <text> [--shelf <id>]\n";
      return 1;
    }
    const QDBusReply<bool> reply = iface.call(QStringLiteral("AddText"), shelfId, args.join(QLatin1Char(' ')));
    if (!reply.isValid() || !reply.value()) {
      err << "kdropshelf: failed to add text\n";
      return 1;
    }
  } else if (cmd == QStringLiteral("list")) {
    const QDBusReply<QString> reply = iface.call(QStringLiteral("ListItemsJson"), shelfId);
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
    if (asJson) {
      out << reply.value() << '\n';
    } else {
      const QJsonArray arr = QJsonDocument::fromJson(reply.value().toUtf8()).array();
      for (const QJsonValue &val : arr) {
        const QJsonObject obj = val.toObject();
        out << obj.value(QStringLiteral("index")).toInt() << '\t'
            << obj.value(QStringLiteral("id")).toString() << '\t'
            << obj.value(QStringLiteral("kind")).toString() << '\t'
            << obj.value(QStringLiteral("name")).toString() << '\n';
      }
    }
  } else if (cmd == QStringLiteral("remove")) {
    if (args.isEmpty()) {
      err << "Usage: kdropshelf remove <index|id> [--shelf <id>]\n";
      return 1;
    }
    bool isIndex = false;
    const int idx = args.at(0).toInt(&isIndex);
    const QDBusReply<bool> reply = isIndex
      ? iface.call(QStringLiteral("RemoveAt"), shelfId, idx)
      : iface.call(QStringLiteral("RemoveById"), shelfId, args.at(0));
    if (!reply.isValid() || !reply.value()) {
      err << "kdropshelf: item not found\n";
      return 1;
    }
  } else if (cmd == QStringLiteral("clear")) {
    iface.call(QStringLiteral("Clear"), shelfId);
  } else if (cmd == QStringLiteral("undo")) {
    const QDBusReply<bool> reply = iface.call(QStringLiteral("Undo"), shelfId);
    if (!reply.isValid() || !reply.value()) {
      err << "kdropshelf: nothing to undo\n";
      return 1;
    }
  } else if (cmd == QStringLiteral("pin")) {
    bool pinned = true;
    if (!args.isEmpty()) {
      const QString v = args.at(0).toLower();
      if (v == QStringLiteral("off") || v == QStringLiteral("false") || v == QStringLiteral("0")) {
        pinned = false;
      } else if (v != QStringLiteral("on") && v != QStringLiteral("true") && v != QStringLiteral("1")) {
        err << "Usage: kdropshelf pin [on|off] [--shelf <id>]\n";
        return 1;
      }
    }
    iface.call(QStringLiteral("SetPinned"), shelfId, pinned);
  } else if (cmd == QStringLiteral("pause")) {
    if (args.isEmpty() || args.at(0).toLower() == QStringLiteral("toggle")) {
      iface.call(QStringLiteral("ToggleTriggersPaused"));
    } else {
      const QString v = args.at(0).toLower();
      if (v == QStringLiteral("on") || v == QStringLiteral("true") || v == QStringLiteral("1")) {
        iface.call(QStringLiteral("SetTriggersPaused"), true);
      } else if (v == QStringLiteral("off") || v == QStringLiteral("false") || v == QStringLiteral("0")) {
        iface.call(QStringLiteral("SetTriggersPaused"), false);
      } else {
        err << "Usage: kdropshelf pause [on|off|toggle]\n";
        return 1;
      }
    }
  } else if (cmd == QStringLiteral("shelves")) {
    const QDBusReply<QString> reply = iface.call(QStringLiteral("ListShelvesJson"));
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
    if (asJson) {
      out << reply.value() << '\n';
    } else {
      const QJsonArray arr = QJsonDocument::fromJson(reply.value().toUtf8()).array();
      for (const QJsonValue &val : arr) {
        const QJsonObject obj = val.toObject();
        out << obj.value(QStringLiteral("id")).toInt() << '\t'
            << obj.value(QStringLiteral("title")).toString()
            << " (" << obj.value(QStringLiteral("itemCount")).toInt() << " items"
            << (obj.value(QStringLiteral("visible")).toBool() ? ", visible" : "")
            << (obj.value(QStringLiteral("pinned")).toBool() ? ", pinned" : "")
            << ")\n";
      }
    }
  } else if (cmd == QStringLiteral("status")) {
    const QDBusReply<QString> reply = iface.call(QStringLiteral("StatusJson"));
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
    if (asJson) {
      out << reply.value() << '\n';
    } else {
      const QJsonObject obj = QJsonDocument::fromJson(reply.value().toUtf8()).object();
      out << "visible: " << (obj.value(QStringLiteral("visible")).toBool() ? "yes" : "no") << '\n'
          << "shelves: " << obj.value(QStringLiteral("shelfCount")).toInt() << '\n'
          << "items: " << obj.value(QStringLiteral("itemCount")).toInt() << '\n'
          << "triggersPaused: " << (obj.value(QStringLiteral("triggersPaused")).toBool() ? "yes" : "no") << '\n'
          << "ipcEnabled: " << (obj.value(QStringLiteral("ipcEnabled")).toBool() ? "yes" : "no") << '\n';
    }
  } else if (cmd == QStringLiteral("new-shelf")) {
    const QDBusReply<int> reply = iface.call(QStringLiteral("NewShelf"), args.join(QLatin1Char(' ')));
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
    out << reply.value() << '\n';
  } else if (cmd == QStringLiteral("reload-config")) {
    iface.call(QStringLiteral("ReloadConfig"));
  }

  return 0;
}

bool forwardToRunningInstance(const QCommandLineParser &parser,
                              const QCommandLineOption &toggleOpt,
                              const QCommandLineOption &showOpt,
                              const QCommandLineOption &hideOpt,
                              const QCommandLineOption &summonOpt,
                              const QCommandLineOption &addOpt,
                              const QCommandLineOption &addTextOpt,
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
  } else if (parser.isSet(addTextOpt)) {
    iface.call(QStringLiteral("AddText"), parser.value(addTextOpt));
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
  const QCommandLineOption addTextOpt(QStringLiteral("add-text"), i18n("Add plain text snippet to the shelf"), QStringLiteral("text"));
  const QCommandLineOption pasteOpt(QStringLiteral("paste"), i18n("Paste clipboard into the shelf and show it"));
  const QCommandLineOption clearOpt(QStringLiteral("clear"), i18n("Clear all staged items from the primary shelf"));
  const QCommandLineOption newShelfOpt(QStringLiteral("new-shelf"), i18n("Spawn an additional floating shelf with optional title"), QStringLiteral("title"));
  const QCommandLineOption settingsOpt(QStringLiteral("settings"), i18n("Open KDropShelf settings"));
  const QCommandLineOption shelfOpt(QStringLiteral("shelf"), i18n("Target shelf ID for CLI subcommands"), QStringLiteral("id"), QStringLiteral("0"));
  const QCommandLineOption jsonOpt(QStringLiteral("json"), i18n("Output query results as JSON"));

  parser.addOption(toggleOpt);
  parser.addOption(showOpt);
  parser.addOption(hideOpt);
  parser.addOption(summonOpt);
  parser.addOption(addOpt);
  parser.addOption(addTextOpt);
  parser.addOption(pasteOpt);
  parser.addOption(clearOpt);
  parser.addOption(newShelfOpt);
  parser.addOption(settingsOpt);
  parser.addOption(shelfOpt);
  parser.addOption(jsonOpt);
  parser.addPositionalArgument(QStringLiteral("uris"), i18n("Optional subcommand or files/URIs to add"), QStringLiteral("[subcommand|uris...]"));

  parser.process(app);
  aboutData.processCommandLine(&parser);

  const QStringList positional = parser.positionalArguments();
  if (!positional.isEmpty() && isSubcommand(positional.at(0))) {
    bool ok = false;
    const int shelfId = parser.value(shelfOpt).toInt(&ok);
    if (!ok || shelfId < 0) {
      QTextStream(stderr) << "kdropshelf: invalid --shelf id\n";
      return 1;
    }
    return runControlSubcommand(positional, shelfId, parser.isSet(jsonOpt));
  }

  if (forwardToRunningInstance(parser, toggleOpt, showOpt, hideOpt, summonOpt, addOpt, addTextOpt, pasteOpt, clearOpt, newShelfOpt, settingsOpt)) {
    return 0;
  }

  AppSettings settings;
  settings.refreshAutostartState();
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
  QObject controlDbusHolder;
  DBusService dbusService(&controller, &model, &actions, &dbusHolder);
  ControlDBusService controlDbusService(&controller, &settings, &controlDbusHolder);
  const auto syncIpcRegistration = [&settings, &dbusService, &controlDbusService]() {
    if (settings.enableIpc()) {
      if (dbusService.registerOnSessionBus()) {
        controlDbusService.registerOnSessionBus();
      }
    } else {
      controlDbusService.unregisterFromSessionBus();
      dbusService.unregisterFromSessionBus();
    }
  };
  syncIpcRegistration();
  QObject::connect(&settings, &AppSettings::enableIpcChanged, &dbusHolder, syncIpcRegistration);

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

  controller.syncEdgeWindow();
  controller.restoreSession();
  QObject::connect(&app, &QCoreApplication::aboutToQuit, &controller, &ShelfController::saveSession);

  if (parser.isSet(addOpt) || !parser.positionalArguments().isEmpty()) {
    QStringList uris = parser.values(addOpt);
    uris.append(parser.positionalArguments());
    model.addUriStrings(uris);
    controller.showShelf();
  } else if (parser.isSet(addTextOpt)) {
    model.addText(parser.value(addTextOpt));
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
