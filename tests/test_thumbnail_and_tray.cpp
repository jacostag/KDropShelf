#include "ActionEngine.h"
#include "AppSettings.h"
#include "ShelfController.h"
#include "ShelfModel.h"
#include "ThumbnailImageProvider.h"
#include "TrayManager.h"

#include <QImage>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest/QtTest>
#include <memory>

class TestThumbnailAndTray : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void testThumbnailProviderScalingAndLifecycle() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString imgPath = dir.filePath(QStringLiteral("sample.png"));
    QImage src(200, 100, QImage::Format_ARGB32);
    src.fill(Qt::blue);
    QVERIFY(src.save(imgPath, "PNG"));

    auto model = std::make_unique<ShelfModel>(dir.filePath(QStringLiteral("tmp")));
    QCOMPARE(model->addUriStrings({QUrl::fromLocalFile(imgPath).toString()}), 1);
    const QString itemId = model->items().at(0).id;
    QVERIFY(!itemId.isEmpty());

    ThumbnailImageProvider provider;
    QSize outSize;
    QVERIFY(provider.requestImage(itemId, &outSize, QSize(64, 64)).isNull());

    // addModel deduplicates and scales keeping aspect ratio
    provider.addModel(nullptr);
    provider.addModel(model.get());
    provider.addModel(model.get());

    const QImage thumb = provider.requestImage(itemId, &outSize, QSize(64, 64));
    QVERIFY(!thumb.isNull());
    QCOMPARE(thumb.size(), QSize(64, 32));
    QCOMPARE(outSize, QSize(64, 32));

    // Unknown ID still returns null
    QVERIFY(provider.requestImage(QStringLiteral("missing-id"), &outSize, QSize(64, 64)).isNull());

    // removeModel stops serving that model
    provider.removeModel(model.get());
    QVERIFY(provider.requestImage(itemId, &outSize, QSize(64, 64)).isNull());

    // Destroyed model QPointer is handled safely
    provider.addModel(model.get());
    model.reset();
    QVERIFY(provider.requestImage(itemId, &outSize, QSize(64, 64)).isNull());
  }

  void testTrayManagerStateUpdatesOffscreen() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    AppSettings settings(dir.filePath(QStringLiteral("kdropshelfrc")), false);
    ShelfModel model(dir.filePath(QStringLiteral("tmp")));
    ActionEngine actions(&model, &settings);
    ShelfController controller(&settings, &model);
    controller.setSessionStateDir(dir.filePath(QStringLiteral("state")));

    TrayManager tray(&controller, &model, &actions);

    // Exercise all tooltip/icon branches cleanly in offscreen mode
    QVERIFY(!controller.triggersPaused());
    controller.toggleTriggersPaused();
    QVERIFY(controller.triggersPaused());

    model.addText(QStringLiteral("staged item"));
    QCOMPARE(model.count(), 1);

    controller.toggleTriggersPaused();
    QVERIFY(!controller.triggersPaused());

    const int secondId = controller.createShelf(QStringLiteral("Second"));
    QVERIFY(secondId > 0);
    QCOMPARE(controller.shelfCount(), 2);

    model.clear();
    QCOMPARE(model.count(), 0);
  }
};

QTEST_MAIN(TestThumbnailAndTray)
#include "test_thumbnail_and_tray.moc"
