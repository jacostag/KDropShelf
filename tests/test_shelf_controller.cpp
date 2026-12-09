#include "ShelfController.h"

#include <QMargins>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QTest>

class TestShelfController : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void testClampInsidePrimaryMonitor() {
    const QRect avail(0, 0, 1920, 1080);
    const QSize shelf(348, 276);

    const QMargins center = ShelfController::clampToScreen(QPoint(960, 540), shelf, avail, 12);
    QCOMPARE(center.left(), 960 - 174);
    QCOMPARE(center.top(), 540 - 36);

    // Top-left overflow clamps to padding
    const QMargins topLeft = ShelfController::clampToScreen(QPoint(0, 0), shelf, avail, 12);
    QCOMPARE(topLeft.left(), 12);
    QCOMPARE(topLeft.top(), 12);

    // Bottom-right overflow clamps within screen bounds
    const QMargins bottomRight = ShelfController::clampToScreen(QPoint(1919, 1079), shelf, avail, 12);
    QCOMPARE(bottomRight.left(), 1920 - 348 - 12);
    QCOMPARE(bottomRight.top(), 1080 - 276 - 12);
  }

  void testClampOnSecondaryOffsetMonitor() {
    // Secondary monitor positioned to the right of a 1920px primary with a 44px top panel
    const QRect avail(1920, 44, 2560, 1396);
    const QSize shelf(348, 276);

    const QMargins m = ShelfController::clampToScreen(QPoint(2500, 300), shelf, avail, 12);
    QCOMPARE(m.left(), (2500 - 1920) - 174);
    QCOMPARE(m.top(), (300 - 44) - 36);
  }
};

QTEST_MAIN(TestShelfController)
#include "test_shelf_controller.moc"
