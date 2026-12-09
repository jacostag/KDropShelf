#include "ActionEngine.h"
#include "AppSettings.h"
#include "ShelfModel.h"

#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

class TestActionEngine : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void testFormatPaths() {
    QVector<ShelfItem> items;
    ShelfItem a;
    a.localPath = QStringLiteral("/tmp/my file's name.txt");
    items.push_back(a);

    ShelfItem b;
    b.localPath = QStringLiteral("/tmp/plain.png");
    items.push_back(b);

    QCOMPARE(
      ActionEngine::formatPaths(items, QStringLiteral("newline")),
      QStringLiteral("/tmp/my file's name.txt\n/tmp/plain.png")
    );
    QCOMPARE(
      ActionEngine::formatPaths(items, QStringLiteral("quoted")),
      QStringLiteral("'/tmp/my file'\\''s name.txt' '/tmp/plain.png'")
    );
    QCOMPARE(
      ActionEngine::formatPaths(items, QStringLiteral("uri")),
      QStringLiteral("file:///tmp/my%20file's%20name.txt\nfile:///tmp/plain.png")
    );
  }

  void testCreateTarZstAndZipArchives() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString sampleFile = workDir.filePath(QStringLiteral("hello world.txt"));
    QFile f(sampleFile);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("KDropShelf archive test payload");
    f.close();

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    settings.setArchiveOutputDir(workDir.filePath(QStringLiteral("out")));
    settings.setZstdCompressionLevel(3);

    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(sampleFile)}), 1);

    ActionEngine engine(&model, &settings);

    // Test tar.zst
    {
      QSignalSpy spy(&engine, &ActionEngine::archiveCreated);
      engine.createArchive(QStringLiteral("tar.zst"));
      QVERIFY(spy.wait(10000));
      QCOMPARE(spy.count(), 1);
      const QUrl archiveUrl = spy.takeFirst().at(0).toUrl();
      QVERIFY(archiveUrl.isLocalFile());
      QFileInfo info(archiveUrl.toLocalFile());
      QVERIFY(info.exists());
      QVERIFY(info.size() > 0);
      QVERIFY(info.fileName().endsWith(QStringLiteral(".tar.zst")));
    }

    // Test zip
    {
      QSignalSpy spy(&engine, &ActionEngine::archiveCreated);
      engine.createArchive(QStringLiteral("zip"));
      QVERIFY(spy.wait(10000));
      QCOMPARE(spy.count(), 1);
      const QUrl archiveUrl = spy.takeFirst().at(0).toUrl();
      QVERIFY(archiveUrl.isLocalFile());
      QFileInfo info(archiveUrl.toLocalFile());
      QVERIFY(info.exists());
      QVERIFY(info.size() > 0);
      QVERIFY(info.fileName().endsWith(QStringLiteral(".zip")));
    }
  }
  void testOpenTextItemCopiesToClipboard() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QVERIFY(model.addText(QStringLiteral("Copy me directly")));

    ActionEngine engine(&model, &settings);
    QSignalSpy toastSpy(&engine, &ActionEngine::toastMessage);

    engine.openItem(0);

    QCOMPARE(toastSpy.count(), 1);
    const QList<QVariant> args = toastSpy.takeFirst();
    QCOMPARE(args.at(0).toString(), QStringLiteral("Copied text to clipboard"));
    QCOMPARE(args.at(1).toBool(), false);
    if (QClipboard *cb = QGuiApplication::clipboard()) {
      QCOMPARE(cb->text(), QStringLiteral("Copy me directly"));
    }
  }

  void testSaveTextSnippetAsTxtAndMd() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    settings.setArchiveOutputDir(workDir.filePath(QStringLiteral("exports")));

    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QVERIFY(model.addText(QStringLiteral("Initial snippet body")));

    ActionEngine engine(&model, &settings);
    QSignalSpy toastSpy(&engine, &ActionEngine::toastMessage);

    const QString txtPath = engine.saveTextItemAsFile(0, QStringLiteral("txt"));
    QVERIFY(!txtPath.isEmpty());
    QVERIFY(txtPath.endsWith(QStringLiteral(".txt")));
    QVERIFY(QFileInfo::exists(txtPath));
    QCOMPARE(model.count(), 2);

    const QString mdPath = engine.saveTextItemAsFile(0, QStringLiteral("md"), QStringLiteral("# Heading\nUpdated body"));
    QVERIFY(!mdPath.isEmpty());
    QVERIFY(mdPath.endsWith(QStringLiteral(".md")));
    QFile mdFile(mdPath);
    QVERIFY(mdFile.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromUtf8(mdFile.readAll()), QStringLiteral("# Heading\nUpdated body"));
    QCOMPARE(model.rawTextAt(0), QStringLiteral("# Heading\nUpdated body"));
    QCOMPARE(model.count(), 3);
    QCOMPARE(toastSpy.count(), 2);
  }
};

QTEST_MAIN(TestActionEngine)
#include "test_action_engine.moc"
