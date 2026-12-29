#include "AppSettings.h"
#include "DBusService.h"
#include "ShelfController.h"
#include "ShelfModel.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class TestControlDBus : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void testControlItemAndShelfOperations() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString cfgPath = dir.filePath(QStringLiteral("kdropshelfrc"));
    AppSettings settings(cfgPath, false);
    QVERIFY(settings.enableIpc());

    ShelfModel model(dir.filePath(QStringLiteral("tmp")));
    ShelfController controller(&settings, &model);
    controller.setSessionStateDir(dir.filePath(QStringLiteral("state")));

    QObject holder;
    ControlDBusService control(&controller, &settings, &holder);

    // Primary shelf item lifecycle
    QVERIFY(control.AddText(0, QStringLiteral("hello ipc")));
    QCOMPARE(model.count(), 1);
    QVERIFY(!control.AddText(0, QString()));

    const QJsonArray items = QJsonDocument::fromJson(control.ListItemsJson(0).toUtf8()).array();
    QCOMPARE(items.size(), 1);
    const QString itemId = items.at(0).toObject().value(QStringLiteral("id")).toString();
    QVERIFY(!itemId.isEmpty());

    QVERIFY(!control.RemoveById(0, QStringLiteral("does-not-exist")));
    QVERIFY(control.RemoveById(0, itemId));
    QCOMPARE(model.count(), 0);
    QVERIFY(control.Undo(0));
    QCOMPARE(model.count(), 1);

    QVERIFY(!control.RemoveAt(0, 99));
    QVERIFY(control.RemoveAt(0, 0));
    QCOMPARE(model.count(), 0);

    QVERIFY(control.AddText(0, QStringLiteral("second item")));
    control.Clear(0);
    QCOMPARE(model.count(), 0);

    // Multi-shelf targeting & pinning
    const int newId = control.NewShelf(QStringLiteral("Scratch"));
    QVERIFY(newId > 0);
    QVERIFY(control.AddText(newId, QStringLiteral("on scratch")));
    control.SetPinned(newId, true);

    const QJsonArray shelves = QJsonDocument::fromJson(control.ListShelvesJson().toUtf8()).array();
    QCOMPARE(shelves.size(), 2);
    bool foundScratch = false;
    for (const QJsonValue &val : shelves) {
      const QJsonObject obj = val.toObject();
      if (obj.value(QStringLiteral("id")).toInt() == newId) {
        foundScratch = true;
        QCOMPARE(obj.value(QStringLiteral("title")).toString(), QStringLiteral("Scratch"));
        QCOMPARE(obj.value(QStringLiteral("itemCount")).toInt(), 1);
        QVERIFY(obj.value(QStringLiteral("pinned")).toBool());
      }
    }
    QVERIFY(foundScratch);

    // Pause / resume triggers & status JSON
    control.SetTriggersPaused(true);
    QVERIFY(controller.triggersPaused());
    control.ToggleTriggersPaused();
    QVERIFY(!controller.triggersPaused());

    const QJsonObject status = QJsonDocument::fromJson(control.StatusJson().toUtf8()).object();
    QCOMPARE(status.value(QStringLiteral("shelfCount")).toInt(), 2);
    QCOMPARE(status.value(QStringLiteral("itemCount")).toInt(), 1);
    QVERIFY(status.value(QStringLiteral("ipcEnabled")).toBool());

    // ReloadConfig picks up external KConfig writes
    {
      auto external = KSharedConfig::openConfig(cfgPath);
      external->group(QStringLiteral("General")).writeEntry(QStringLiteral("EnableIpc"), false);
      external->sync();
    }
    QSignalSpy ipcSpy(&settings, &AppSettings::enableIpcChanged);
    control.ReloadConfig();
    QCOMPARE(ipcSpy.count(), 1);
    QVERIFY(!settings.enableIpc());

    // Invalid shelf ID fails safely
    QCOMPARE(control.AddUris(999, {QStringLiteral("file:///tmp/nonexistent")}), 0);
    QVERIFY(!control.AddText(999, QStringLiteral("x")));
    QVERIFY(!control.Undo(999));
    QVERIFY(!control.RemoveAt(999, 0));
  }
};

QTEST_MAIN(TestControlDBus)
#include "test_control_dbus.moc"
