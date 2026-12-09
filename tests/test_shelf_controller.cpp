#include "AppSettings.h"
#include "ShelfController.h"

#include <QMargins>
#include <QPoint>
#include <QQuickWindow>
#include <QRect>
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

    controller.beginWindowDrag();
    controller.moveBy(40, 25);
    controller.endWindowDrag();

    QVERIFY(controller.hasCustomPosition());
    QCOMPARE(controller.currentMargins().left(), before.left() + 40);
    QCOMPARE(controller.currentMargins().top(), before.top() + 25);

    // Negative overflow clamps cleanly to minimum 8px margin
    controller.moveBy(-5000, -5000);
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
    controller.moveBy(100, 50);
    const QMargins remembered = controller.currentMargins();
    controller.updateCursorPos(500, 500);
    controller.showShelf();
    QCOMPARE(controller.currentMargins(), remembered);
  }
};

QTEST_MAIN(TestShelfController)
#include "test_shelf_controller.moc"
