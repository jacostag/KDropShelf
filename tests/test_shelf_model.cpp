#include "ShelfModel.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QMimeData>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

class TestShelfModel : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void testAddAndDeduplicateFiles() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString fileA = workDir.filePath(QStringLiteral("alpha.txt"));
    QFile f(fileA);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("hello world");
    f.close();

    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(fileA)}), 1);
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.totalSizeBytes(), 11);

    // Duplicate should be ignored
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(fileA)}), 0);
    QCOMPARE(model.count(), 1);
  }

  void testAddTextUrlAndImageMaterialization() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    const QString stagingDir = workDir.filePath(QStringLiteral("staging"));

    {
      ShelfModel model(stagingDir);
      QVERIFY(model.addText(QStringLiteral("Quick note snippet")));
      QVERIFY(model.addText(QStringLiteral("https://kde.org/plasma-desktop")));

      QImage img(16, 16, QImage::Format_ARGB32);
      img.fill(Qt::blue);
      QVERIFY(model.addImage(img, QStringLiteral("shot.png")));
      QCOMPARE(model.count(), 3);

      const QStringList paths = model.materializeAllToLocalPaths();
      QCOMPARE(paths.size(), 3);
      for (const QString &p : paths) {
        QVERIFY2(QFile::exists(p), qPrintable(p));
      }

      std::unique_ptr<QMimeData> mime(model.buildMimeDataForAll());
      QVERIFY(mime->hasUrls());
      QCOMPARE(mime->urls().size(), 3);
    }

    // Temp staging directory should be cleaned up on destruction
    QVERIFY(!QDir(stagingDir).exists());
  }

  void testRemoveAndClear() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QVERIFY(model.addText(QStringLiteral("one")));
    QVERIFY(model.addText(QStringLiteral("two")));
    QCOMPARE(model.count(), 2);

    model.removeAt(0);
    QCOMPARE(model.count(), 1);
    model.clear();
    QCOMPARE(model.count(), 0);
  }
};

QTEST_MAIN(TestShelfModel)
#include "test_shelf_model.moc"
