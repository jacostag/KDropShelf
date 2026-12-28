#include "AppSettings.h"
#include "ShelfController.h"
#include "ShelfModel.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QMargins>
#include <QPoint>
#include <QQuickWindow>
#include <QRect>
#include <QSignalSpy>
#include <QSize>
#include <QTemporaryDir>
#include <QTest>

class TestShelfController : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void testClampInsidePrimaryMonitor() {
    const QRect avail(0, 0, 1920, 1080);
    const QSize shelf(348, 276);

    // Center spawns 24px to the right of cursor
    const QMargins center = ShelfController::clampToScreen(QPoint(960, 540), shelf, avail, 12);
    QCOMPARE(center.left(), 960 + 24);
    QCOMPARE(center.top(), 540 - 36);

    // Top-left places 24px right of cursor, top clamped to padding
    const QMargins topLeft = ShelfController::clampToScreen(QPoint(0, 0), shelf, avail, 12);
    QCOMPARE(topLeft.left(), 24);
    QCOMPARE(topLeft.top(), 12);

    // Near right edge flips 24px to the left of cursor instead of overlapping it
    const QMargins bottomRight = ShelfController::clampToScreen(QPoint(1919, 1079), shelf, avail, 12);
    QCOMPARE(bottomRight.left(), 1919 - 348 - 24);
    QCOMPARE(bottomRight.top(), 1080 - 276 - 12);
  }

  void testClampOnSecondaryOffsetMonitor() {
    // Secondary monitor positioned to the right of a 1920px primary with a 44px top panel
    const QRect avail(1920, 44, 2560, 1396);
    const QSize shelf(348, 276);

    const QMargins m = ShelfController::clampToScreen(QPoint(2500, 300), shelf, avail, 12);
    QCOMPARE(m.left(), (2500 - 1920) + 24);
    QCOMPARE(m.top(), (300 - 44) - 36);
  }

  void testMoveByClampsAndRemembersPosition() {
    ShelfController controller(nullptr, nullptr);
    QQuickWindow win;
    win.resize(348, 276);
    controller.attachShelfWindow(&win);

    QVERIFY(!controller.hasCustomPosition());
    const QMargins before = controller.currentMargins();

    controller.beginWindowDragFor(0);
    controller.moveByFor(0, 40, 25);
    controller.endWindowDragFor(0);

    QVERIFY(controller.hasCustomPosition());
    QCOMPARE(controller.currentMargins().left(), before.left() + 40);
    QCOMPARE(controller.currentMargins().top(), before.top() + 25);

    // Negative overflow clamps cleanly to minimum 8px margin
    controller.moveByFor(0, -5000, -5000);
    QCOMPARE(controller.currentMargins().left(), 8);
    QCOMPARE(controller.currentMargins().top(), 8);
  }

  void testSpawnNearCursorBehavior() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    QVERIFY(settings.spawnNearCursor());

    ShelfController controller(&settings, nullptr);
    QQuickWindow win;
    win.resize(348, 276);
    controller.attachShelfWindow(&win);

    // When enabled, showShelf() spawns next to the last synced cursor position
    controller.updateCursorPos(200, 200);
    controller.showShelf();
    QCOMPARE(controller.currentMargins().left(), 200 + 24);
    QCOMPARE(controller.currentMargins().top(), 200 - 36);
    controller.hideShelf();

    // When disabled, showShelf() restores the last dragged custom position
    settings.setSpawnNearCursor(false);
    controller.moveByFor(0, 100, 50);
    const QMargins remembered = controller.currentMargins();
    controller.updateCursorPos(500, 500);
    controller.showShelf();
    QCOMPARE(controller.currentMargins(), remembered);
  }

  void testMultiShelfLifecycleAndToggle() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel primaryModel(workDir.filePath(QStringLiteral("staging-primary")));
    ShelfController controller(&settings, &primaryModel);

    QQuickWindow primaryWin;
    primaryWin.resize(348, 276);
    controller.attachShelfWindow(&primaryWin);
    controller.showShelf();

    QCOMPARE(controller.shelfCount(), 1);
    QVERIFY(primaryModel.addText(QStringLiteral("Primary item")));
    QCOMPARE(controller.totalItemCount(), 1);

    // Spawn secondary shelf
    const int secondId = controller.createShelf(QStringLiteral("Images for slides"), 0);
    QVERIFY(secondId > 0);
    QCOMPARE(controller.shelfCount(), 2);
    QCOMPARE(controller.shelfTitle(secondId), QStringLiteral("Images for slides"));

    ShelfModel *secondModel = controller.modelForShelf(secondId);
    QVERIFY(secondModel != nullptr);
    QVERIFY(secondModel->addText(QStringLiteral("Slide note")));
    QCOMPARE(controller.totalItemCount(), 2);

    // Rename & move secondary independently
    controller.setShelfTitle(secondId, QStringLiteral("Attachments for email"));
    QCOMPARE(controller.shelfTitle(secondId), QStringLiteral("Attachments for email"));
    const QMargins before = controller.currentMargins(secondId);
    controller.moveByFor(secondId, 20, 15);
    QCOMPARE(controller.currentMargins(secondId).left(), before.left() + 20);
    QCOMPARE(controller.currentMargins(secondId).top(), before.top() + 15);

    // Toggle hides both, then restores both
    controller.toggleShelf();
    QVERIFY(!controller.shelfVisible());
    controller.toggleShelf();
    QVERIFY(controller.shelfVisible());

    // hideShelfFor on secondary hides without destroying it
    controller.hideShelfFor(secondId);
    QCOMPARE(controller.shelfCount(), 2);
    QVERIFY(controller.modelForShelf(secondId) != nullptr);

    // Closing secondary destroys it and removes its items from total count
    controller.closeShelf(secondId);
    QCOMPARE(controller.shelfCount(), 1);
    QCOMPARE(controller.totalItemCount(), 1);
    QVERIFY(controller.modelForShelf(secondId) == nullptr);
  }

  void testSessionPersistenceRoundTripAndPurge() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    const QString stateDir = workDir.filePath(QStringLiteral("state"));

    const QString realFile = workDir.filePath(QStringLiteral("notes.txt"));
    QFile f(realFile);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("persisted file");
    f.close();

    {
      AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
      QVERIFY(!settings.persistSession());
      settings.setPersistSession(true);

      ShelfModel primaryModel(workDir.filePath(QStringLiteral("staging-1")));
      ShelfController controller(&settings, &primaryModel);
      controller.setSessionStateDir(stateDir);

      QQuickWindow primaryWin;
      primaryWin.resize(348, 276);
      controller.attachShelfWindow(&primaryWin);
      controller.setShelfTitle(0, QStringLiteral("Inbox"));

      QCOMPARE(primaryModel.addUrls({QUrl::fromLocalFile(realFile)}), 1);
      QVERIFY(primaryModel.addText(QStringLiteral("Remember me")));
      QImage shot(24, 24, QImage::Format_ARGB32);
      shot.fill(Qt::green);
      QVERIFY(primaryModel.addImage(shot, QStringLiteral("clip.png")));

      const int secondId = controller.createShelf(QStringLiteral("Slides"), 0);
      QVERIFY(secondId > 0);
      QVERIFY(controller.modelForShelf(secondId)->addText(QStringLiteral("https://kde.org")));
      QVERIFY(controller.modelForShelf(secondId)->addText(QStringLiteral("Slide caption")));

      controller.saveSession();
      QVERIFY(QFile::exists(QDir(stateDir).filePath(QStringLiteral("session.json"))));
    }

    // Restore into a completely fresh controller/model
    {
      AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
      QVERIFY(settings.persistSession());

      ShelfModel restoredPrimary(workDir.filePath(QStringLiteral("staging-2")));
      ShelfController restored(&settings, &restoredPrimary);
      restored.setSessionStateDir(stateDir);

      QQuickWindow primaryWin;
      primaryWin.resize(348, 276);
      restored.attachShelfWindow(&primaryWin);
      restored.restoreSession();

      QCOMPARE(restored.shelfCount(), 2);
      QCOMPARE(restored.shelfTitle(0), QStringLiteral("Inbox"));
      QCOMPARE(restoredPrimary.count(), 3);
      QCOMPARE(restored.totalItemCount(), 5);

      // Disabling persistence immediately purges saved session and blobs
      settings.setPersistSession(false);
      QVERIFY(!QFile::exists(QDir(stateDir).filePath(QStringLiteral("session.json"))));
      QVERIFY(!QDir(QDir(stateDir).filePath(QStringLiteral("blobs"))).exists());
    }
  }

  void testAutostartXdgFallbackAndResetDefaults() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    const QString autostartDir = workDir.filePath(QStringLiteral("autostart"));
    const QString desktopPath = QDir(autostartDir).filePath(QStringLiteral("org.kde.kdropshelf.desktop"));

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    settings.setAutostartOverrideForTesting(autostartDir, true);

    QVERIFY(!settings.autostart());
    QVERIFY(!QFile::exists(desktopPath));

    settings.setAutostart(true);
    QVERIFY(settings.autostart());
    QVERIFY(QFile::exists(desktopPath));

    QFile desktopFile(desktopPath);
    QVERIFY(desktopFile.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString content = QString::fromUtf8(desktopFile.readAll());
    QVERIFY(content.contains(QStringLiteral("[Desktop Entry]")));
    QVERIFY(content.contains(QStringLiteral("Exec=")));
    QVERIFY(content.contains(QStringLiteral("Icon=kdropshelf")));
    QVERIFY(!content.contains(QStringLiteral("--toggle")));

    // Reset Defaults must preserve the user's Autostart setting
    settings.resetDefaults();
    QVERIFY(settings.autostart());
    QVERIFY(QFile::exists(desktopPath));

    // Self-heal stale Exec= path back to running executable
    {
      QFile f(desktopPath);
      QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
      f.write("[Desktop Entry]\nType=Application\nName=KDropShelf\nExec=/nonexistent/old/kdropshelf\nIcon=kdropshelf\n");
    }
    settings.refreshAutostartState();
    {
      QFile f(desktopPath);
      QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
      const QString healed = QString::fromUtf8(f.readAll());
      QVERIFY(!healed.contains(QStringLiteral("/nonexistent/old/kdropshelf")));
      QVERIFY(healed.contains(QStringLiteral("Exec=")));
    }

    settings.setAutostart(false);
    QVERIFY(!settings.autostart());
    QVERIFY(!QFile::exists(desktopPath));
  }

  void testOnboardingDismissedPersistence() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    const QString rcPath = workDir.filePath(QStringLiteral("testrc"));

    {
      AppSettings settings(rcPath, false);
      QVERIFY(!settings.onboardingDismissed());
      settings.setOnboardingDismissed(true);
      QVERIFY(settings.onboardingDismissed());
      // Reset Defaults preserves onboardingDismissed
      settings.resetDefaults();
      QVERIFY(settings.onboardingDismissed());
    }

    {
      AppSettings reloaded(rcPath, false);
      QVERIFY(reloaded.onboardingDismissed());
    }
  }

  void testTriggersPausedToggleAndEdgeGuard() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfController controller(&settings, nullptr);

    QQuickWindow shelfWin;
    shelfWin.resize(348, 276);
    controller.attachShelfWindow(&shelfWin);

    QQuickWindow edgeWin;
    edgeWin.resize(10, 600);
    controller.attachEdgeWindow(&edgeWin);

    QSignalSpy pausedSpy(&controller, &ShelfController::triggersPausedChanged);
    QVERIFY(!controller.triggersPaused());

    // Pause triggers: edge summon is blocked while manual toggleShelf still works
    controller.toggleTriggersPaused();
    QVERIFY(controller.triggersPaused());
    QCOMPARE(pausedSpy.count(), 1);
    QVERIFY(!edgeWin.isVisible());

    controller.summonAtEdge(5, 200);
    QVERIFY(!controller.shelfVisible());

    // Manual toggleShelf still works while triggers are paused
    controller.toggleShelf();
    QVERIFY(controller.shelfVisible());
    controller.hideShelf();
    QVERIFY(!controller.shelfVisible());

    // Re-enable triggers: edge summon works again
    controller.toggleTriggersPaused();
    QVERIFY(!controller.triggersPaused());
    QCOMPARE(pausedSpy.count(), 2);

    controller.summonAtEdge(5, 200);
    QVERIFY(controller.shelfVisible());
  }

  void testLazyQmlEngineAndNonPersistentWindows() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    settings.setEnableEdgeZone(false);

    ShelfController controller(&settings, nullptr);
    int factoryCalls = 0;
    controller.setQmlEngineFactory([&factoryCalls]() -> QQmlApplicationEngine * {
      ++factoryCalls;
      return nullptr;
    });

    // With edge zone disabled, syncEdgeWindow() must not trigger QML engine creation
    controller.syncEdgeWindow();
    QCOMPARE(factoryCalls, 0);

    // Attached windows get non-persistent scene graph/graphics configured
    QQuickWindow shelfWin;
    QQuickWindow edgeWin;
    QQuickWindow settingsWin;
    controller.attachShelfWindow(&shelfWin);
    controller.attachEdgeWindow(&edgeWin);
    controller.attachSettingsWindow(&settingsWin);
    QVERIFY(!shelfWin.isPersistentSceneGraph());
    QVERIFY(!shelfWin.isPersistentGraphics());
    QVERIFY(!edgeWin.isPersistentSceneGraph());
    QVERIFY(!edgeWin.isPersistentGraphics());
    QVERIFY(!settingsWin.isPersistentSceneGraph());
    QVERIFY(!settingsWin.isPersistentGraphics());
  }
};

QTEST_MAIN(TestShelfController)
#include "test_shelf_controller.moc"
