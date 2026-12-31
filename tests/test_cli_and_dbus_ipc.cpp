#include "ActionEngine.h"
#include "AppSettings.h"
#include "CliHandler.h"
#include "DBusService.h"
#include "ShelfController.h"
#include "ShelfModel.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest/QtTest>

namespace {

int runCliProcess(const QStringList &args,
                  const QProcessEnvironment &env,
                  QString *stdOut,
                  QString *stdErr) {
  QProcess proc;
  proc.setProcessEnvironment(env);
  proc.start(QStringLiteral(KDROPSHELF_BIN), args);
  if (!proc.waitForStarted(5000)) {
    if (stdErr) {
      *stdErr = QStringLiteral("failed to start kdropshelf");
    }
    return -1;
  }

  QEventLoop loop;
  QObject::connect(&proc, &QProcess::finished, &loop, &QEventLoop::quit);
  QTimer::singleShot(10000, &loop, [&proc, &loop]() {
    if (proc.state() != QProcess::NotRunning) {
      proc.kill();
    }
    loop.quit();
  });
  if (proc.state() != QProcess::NotRunning) {
    loop.exec();
  }

  if (stdOut) {
    *stdOut = QString::fromUtf8(proc.readAllStandardOutput());
  }
  if (stdErr) {
    *stdErr = QString::fromUtf8(proc.readAllStandardError());
  }
  return proc.exitStatus() == QProcess::NormalExit ? proc.exitCode() : -1;
}

} // namespace

class TestCliAndDBusIpc : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void testSubcommandRecognition() {
    const QStringList valid = {
      QStringLiteral("toggle"),   QStringLiteral("show"),       QStringLiteral("hide"),
      QStringLiteral("add"),      QStringLiteral("add-text"),   QStringLiteral("list"),
      QStringLiteral("remove"),   QStringLiteral("clear"),      QStringLiteral("undo"),
      QStringLiteral("pin"),      QStringLiteral("pause"),      QStringLiteral("shelves"),
      QStringLiteral("status"),   QStringLiteral("new-shelf"),  QStringLiteral("reload-config"),
    };
    for (const QString &cmd : valid) {
      QVERIFY2(CliHandler::isSubcommand(cmd), qPrintable(cmd));
    }
    QVERIFY(!CliHandler::isSubcommand(QStringLiteral("/tmp/somefile.txt")));
    QVERIFY(!CliHandler::isSubcommand(QStringLiteral("unknown-cmd")));
    QVERIFY(!CliHandler::isSubcommand(QString()));
  }

  void testNoDaemonAndInvalidShelfArgs() {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
    env.insert(QStringLiteral("DBUS_SESSION_BUS_ADDRESS"), QString());

    QString out, err;
    QCOMPARE(runCliProcess({QStringLiteral("status")}, env, &out, &err), 1);
    QVERIFY2(err.contains(QStringLiteral("not running or IPC is disabled")), qPrintable(err));

    QCOMPARE(runCliProcess({QStringLiteral("toggle"), QStringLiteral("--shelf"), QStringLiteral("abc")}, env, &out, &err), 1);
    QVERIFY2(err.contains(QStringLiteral("invalid --shelf id")), qPrintable(err));

    QCOMPARE(runCliProcess({QStringLiteral("toggle"), QStringLiteral("--shelf"), QStringLiteral("-2")}, env, &out, &err), 1);
    QVERIFY2(err.contains(QStringLiteral("invalid --shelf id")), qPrintable(err));
  }

  void testLiveSessionBusRoundTripAndIpcToggle() {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
      QSKIP("No session D-Bus available; run via ctest (dbus-run-session)");
    }
    if (qEnvironmentVariableIsEmpty("KDROPSHELF_PRIVATE_DBUS")
        && bus.interface()->isServiceRegistered(QString::fromLatin1(DBusService::ServiceName))) {
      QSKIP("Real kdropshelf daemon already owns org.kde.kdropshelf; run via ctest (dbus-run-session)");
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString cfgPath = dir.filePath(QStringLiteral("kdropshelfrc"));
    AppSettings settings(cfgPath, false);
    ShelfModel model(dir.filePath(QStringLiteral("tmp")));
    ActionEngine actions(&model, &settings);
    ShelfController controller(&settings, &model);
    controller.setSessionStateDir(dir.filePath(QStringLiteral("state")));

    QObject dbusHolder;
    QObject controlHolder;
    DBusService dbusService(&controller, &model, &actions, &dbusHolder);
    ControlDBusService controlService(&controller, &settings, &controlHolder);

    const auto syncIpc = [&settings, &dbusService, &controlService]() {
      if (settings.enableIpc()) {
        if (dbusService.registerOnSessionBus()) {
          controlService.registerOnSessionBus();
        }
      } else {
        controlService.unregisterFromSessionBus();
        dbusService.unregisterFromSessionBus();
      }
    };
    syncIpc();
    QObject::connect(&settings, &AppSettings::enableIpcChanged, &dbusHolder, syncIpc);

    QVERIFY(bus.interface()->isServiceRegistered(QString::fromLatin1(DBusService::ServiceName)));

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));

    QString out, err;

    // status (--json and plain text)
    QCOMPARE(runCliProcess({QStringLiteral("status"), QStringLiteral("--json")}, env, &out, &err), 0);
    QJsonObject st = QJsonDocument::fromJson(out.toUtf8()).object();
    QCOMPARE(st.value(QStringLiteral("shelfCount")).toInt(), 1);
    QCOMPARE(st.value(QStringLiteral("itemCount")).toInt(), 0);
    QVERIFY(st.value(QStringLiteral("ipcEnabled")).toBool());

    QCOMPARE(runCliProcess({QStringLiteral("status")}, env, &out, &err), 0);
    QVERIFY(out.contains(QStringLiteral("shelves: 1")));

    // add-text, list, remove by ID, undo
    QCOMPARE(runCliProcess({QStringLiteral("add-text"), QStringLiteral("hello"), QStringLiteral("dbus")}, env, &out, &err), 0);
    QCOMPARE(model.count(), 1);

    QCOMPARE(runCliProcess({QStringLiteral("list"), QStringLiteral("--json")}, env, &out, &err), 0);
    const QJsonArray items = QJsonDocument::fromJson(out.toUtf8()).array();
    QCOMPARE(items.size(), 1);
    const QString itemId = items.at(0).toObject().value(QStringLiteral("id")).toString();
    QVERIFY(!itemId.isEmpty());

    QCOMPARE(runCliProcess({QStringLiteral("list")}, env, &out, &err), 0);
    QVERIFY(out.contains(itemId));

    QCOMPARE(runCliProcess({QStringLiteral("remove"), itemId}, env, &out, &err), 0);
    QCOMPARE(model.count(), 0);

    QCOMPARE(runCliProcess({QStringLiteral("undo")}, env, &out, &err), 0);
    QCOMPARE(model.count(), 1);

    // multi-shelf, pin, shelves --json
    QCOMPARE(runCliProcess({QStringLiteral("new-shelf"), QStringLiteral("Work")}, env, &out, &err), 0);
    bool idOk = false;
    const int workId = out.trimmed().toInt(&idOk);
    QVERIFY(idOk && workId > 0);

    QCOMPARE(runCliProcess({QStringLiteral("add-text"), QStringLiteral("--shelf"), QString::number(workId), QStringLiteral("note")}, env, &out, &err), 0);
    QCOMPARE(runCliProcess({QStringLiteral("pin"), QStringLiteral("on"), QStringLiteral("--shelf"), QString::number(workId)}, env, &out, &err), 0);

    QCOMPARE(runCliProcess({QStringLiteral("shelves"), QStringLiteral("--json")}, env, &out, &err), 0);
    const QJsonArray shelves = QJsonDocument::fromJson(out.toUtf8()).array();
    QCOMPARE(shelves.size(), 2);
    bool foundWork = false;
    for (const QJsonValue &v : shelves) {
      const QJsonObject o = v.toObject();
      if (o.value(QStringLiteral("id")).toInt() == workId) {
        foundWork = true;
        QCOMPARE(o.value(QStringLiteral("title")).toString(), QStringLiteral("Work"));
        QCOMPARE(o.value(QStringLiteral("itemCount")).toInt(), 1);
        QVERIFY(o.value(QStringLiteral("pinned")).toBool());
      }
    }
    QVERIFY(foundWork);

    // pause on/off/toggle
    QCOMPARE(runCliProcess({QStringLiteral("pause"), QStringLiteral("on")}, env, &out, &err), 0);
    QVERIFY(controller.triggersPaused());
    QCOMPARE(runCliProcess({QStringLiteral("pause"), QStringLiteral("off")}, env, &out, &err), 0);
    QVERIFY(!controller.triggersPaused());
    QCOMPARE(runCliProcess({QStringLiteral("pause"), QStringLiteral("toggle")}, env, &out, &err), 0);
    QVERIFY(controller.triggersPaused());

    // invalid subcommand args return 1
    QCOMPARE(runCliProcess({QStringLiteral("add")}, env, &out, &err), 1);
    QCOMPARE(runCliProcess({QStringLiteral("add-text")}, env, &out, &err), 1);
    QCOMPARE(runCliProcess({QStringLiteral("remove")}, env, &out, &err), 1);
    QCOMPARE(runCliProcess({QStringLiteral("remove"), QStringLiteral("999")}, env, &out, &err), 1);
    QCOMPARE(runCliProcess({QStringLiteral("pin"), QStringLiteral("maybe")}, env, &out, &err), 1);
    QCOMPARE(runCliProcess({QStringLiteral("pause"), QStringLiteral("maybe")}, env, &out, &err), 1);

    // reload-config disabling IPC unregisters org.kde.kdropshelf on the live bus
    {
      auto external = KSharedConfig::openConfig(cfgPath);
      external->group(QStringLiteral("General")).writeEntry(QStringLiteral("EnableIpc"), false);
      external->sync();
    }
    QCOMPARE(runCliProcess({QStringLiteral("reload-config")}, env, &out, &err), 0);
    QVERIFY(!settings.enableIpc());
    QVERIFY(!bus.interface()->isServiceRegistered(QString::fromLatin1(DBusService::ServiceName)));

    QCOMPARE(runCliProcess({QStringLiteral("status")}, env, &out, &err), 1);
    QVERIFY2(err.contains(QStringLiteral("not running or IPC is disabled")), qPrintable(err));

    // Re-enabling IPC restores service registration
    settings.setEnableIpc(true);
    QVERIFY(bus.interface()->isServiceRegistered(QString::fromLatin1(DBusService::ServiceName)));
    QCOMPARE(runCliProcess({QStringLiteral("status"), QStringLiteral("--json")}, env, &out, &err), 0);

    controlService.unregisterFromSessionBus();
    dbusService.unregisterFromSessionBus();
  }
};

QTEST_MAIN(TestCliAndDBusIpc)
#include "test_cli_and_dbus_ipc.moc"
