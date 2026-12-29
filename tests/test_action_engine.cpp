#include "ActionEngine.h"
#include "AppSettings.h"
#include "ShelfModel.h"

#include <QBuffer>
#include <QClipboard>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QMimeData>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTcpSocket>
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

  void testQuickImageActions() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString origPng = workDir.filePath(QStringLiteral("wide.png"));
    QImage src(2400, 1200, QImage::Format_RGB32);
    src.fill(Qt::darkCyan);
    QVERIFY(src.save(origPng, "PNG"));

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(origPng)}), 1);
    QVERIFY(model.hasImages());

    ActionEngine engine(&model, &settings);

    // Convert to JPEG (non-destructive, original PNG stays untouched)
    QCOMPARE(engine.processImages(QStringLiteral("jpeg"), 0), 1);
    QVERIFY(model.items().at(0).localPath.endsWith(QStringLiteral(".jpg")));
    QVERIFY(model.items().at(0).isTempFile);
    QVERIFY(QFileInfo::exists(origPng));

    // Shrink for Chat (2400x1200 -> 1600x800)
    QCOMPARE(engine.processImages(QStringLiteral("shrink"), 0), 1);
    QImage shrunk(model.items().at(0).localPath);
    QVERIFY(!shrunk.isNull());
    QCOMPARE(shrunk.width(), 1600);
    QCOMPARE(shrunk.height(), 800);

    // Strip EXIF
    QCOMPARE(engine.processImages(QStringLiteral("strip-exif"), -1), 1);
    QVERIFY(QFileInfo::exists(model.items().at(0).localPath));
  }

  void testBatchRenameNonDestructive() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString fileA = workDir.filePath(QStringLiteral("My Photo (1).TXT"));
    const QString fileB = workDir.filePath(QStringLiteral("Another Pic!!.txt"));
    for (const QString &p : {fileA, fileB}) {
      QFile f(p);
      QVERIFY(f.open(QIODevice::WriteOnly));
      f.write("sample");
      f.close();
    }

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(fileA), QUrl::fromLocalFile(fileB)}), 2);

    ActionEngine engine(&model, &settings);
    QCOMPARE(engine.batchRename(QStringLiteral("slide"), QString(), true, true), 2);
    QCOMPARE(model.items().at(0).name, QStringLiteral("slide-01.txt"));
    QCOMPARE(model.items().at(1).name, QStringLiteral("slide-02.txt"));
    QVERIFY(model.items().at(0).isTempFile);
    QVERIFY(QFileInfo::exists(fileA));
    QVERIFY(QFileInfo::exists(fileB));
  }

  void testLanShareServerAndQrCode() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString fileA = workDir.filePath(QStringLiteral("hello.txt"));
    QFile f(fileA);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("LAN share payload 123");
    f.close();

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(fileA)}), 1);

    ActionEngine engine(&model, &settings);
    QVERIFY(engine.startLanShare());
    QVERIFY(engine.lanShareActive());
    QVERIFY(engine.lanShareUrl().contains(QStringLiteral("/s/")));
    QVERIFY(engine.lanShareQrDataUrl().startsWith(QStringLiteral("data:image/png;base64,")));

    auto httpGet = [&](const QByteArray &request) -> QByteArray {
      QTcpSocket client;
      QByteArray response;
      bool finished = false;
      QObject::connect(&client, &QTcpSocket::connected, &client, [&]() {
        client.write(request);
      });
      QObject::connect(&client, &QTcpSocket::readyRead, &client, [&]() {
        response.append(client.readAll());
      });
      QObject::connect(&client, &QTcpSocket::disconnected, &client, [&]() {
        response.append(client.readAll());
        finished = true;
      });
      client.connectToHost(QStringLiteral("127.0.0.1"), engine.lanSharePort());
      QElapsedTimer timer;
      timer.start();
      while (!finished && timer.elapsed() < 3000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
      }
      return response;
    };

    const QByteArray req = QByteArray("GET /s/") + engine.lanShareToken().toUtf8() + "/file/0 HTTP/1.1\r\nHost: localhost\r\n\r\n";
    const QByteArray response = httpGet(req);
    QVERIFY2(response.startsWith("HTTP/1.1 200 OK"), response.constData());
    QVERIFY(response.contains("LAN share payload 123"));

    // Wrong token must return 404
    const QByteArray badResp = httpGet("GET /s/wrongtok/ HTTP/1.1\r\nHost: localhost\r\n\r\n");
    QVERIFY2(badResp.startsWith("HTTP/1.1 404 Not Found"), badResp.constData());

    engine.stopLanShare();
    QVERIFY(!engine.lanShareActive());
  }

  void testCustomActionHook() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString fileA = workDir.filePath(QStringLiteral("report.txt"));
    QFile f(fileA);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("report body");
    f.close();

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    settings.addCustomAction(
      QStringLiteral("Echo Link"),
      QStringLiteral("printf 'https://example.invalid/ok' && test -f %f"),
      true
    );
    const QString actionId = settings.customActions().last().toMap().value(QStringLiteral("id")).toString();
    QVERIFY(!actionId.isEmpty());

    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(fileA)}), 1);

    ActionEngine engine(&model, &settings);
    QSignalSpy doneSpy(&engine, &ActionEngine::customActionFinished);
    engine.runCustomActionById(actionId);
    QVERIFY(doneSpy.wait(5000));
    QCOMPARE(doneSpy.count(), 1);
    const QList<QVariant> args = doneSpy.takeFirst();
    QCOMPARE(args.at(0).toBool(), true);
    QCOMPARE(args.at(1).toString(), QStringLiteral("https://example.invalid/ok"));
  }

  void testCopySingleItem() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString fileA = workDir.filePath(QStringLiteral("alpha.txt"));
    QFile f(fileA);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("alpha");
    f.close();

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(fileA)}), 1);
    QVERIFY(model.addText(QStringLiteral("Single snippet text")));

    ActionEngine engine(&model, &settings);
    QSignalSpy toastSpy(&engine, &ActionEngine::toastMessage);

    engine.copyItem(0);
    engine.copyItem(1);
    QCOMPARE(toastSpy.count(), 2);
    if (QClipboard *cb = QGuiApplication::clipboard()) {
      QCOMPARE(cb->text(), QStringLiteral("Single snippet text"));
    }
  }

  void testInternalClipboardWriteGuard() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QVERIFY(model.addText(QStringLiteral("Guarded text")));

    ActionEngine engine(&model, &settings);
    QVERIFY(!engine.isRecentInternalClipboardWrite());
    engine.copyItem(0);
    if (QGuiApplication::clipboard()) {
      QVERIFY(engine.isRecentInternalClipboardWrite());
    }
  }

  void testBuildPreviewForImageTextAndFile() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString imgPath = workDir.filePath(QStringLiteral("preview.png"));
    QImage img(320, 200, QImage::Format_RGB32);
    img.fill(Qt::darkBlue);
    QVERIFY(img.save(imgPath, "PNG"));

    const QString mdPath = workDir.filePath(QStringLiteral("readme.md"));
    QFile md(mdPath);
    QVERIFY(md.open(QIODevice::WriteOnly));
    md.write("# Hello Quick Look\nLine 2");
    md.close();

    const QString subDir = workDir.filePath(QStringLiteral("folderA"));
    QVERIFY(QDir().mkpath(subDir));

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(imgPath), QUrl::fromLocalFile(mdPath), QUrl::fromLocalFile(subDir)}), 3);
    QVERIFY(model.addText(QStringLiteral("Snippet quick preview")));

    ActionEngine engine(&model, &settings);

    const QVariantMap imgPrev = engine.buildPreview(0);
    QCOMPARE(imgPrev.value(QStringLiteral("mode")).toString(), QStringLiteral("image"));
    QVERIFY(imgPrev.value(QStringLiteral("subtitle")).toString().contains(QStringLiteral("320 × 200")));
    QVERIFY(!imgPrev.value(QStringLiteral("imageSource")).toString().isEmpty());

    const QVariantMap mdPrev = engine.buildPreview(1);
    QCOMPARE(mdPrev.value(QStringLiteral("mode")).toString(), QStringLiteral("text"));
    QCOMPARE(mdPrev.value(QStringLiteral("textContent")).toString(), QStringLiteral("# Hello Quick Look\nLine 2"));

    const QVariantMap dirPrev = engine.buildPreview(2);
    QCOMPARE(dirPrev.value(QStringLiteral("mode")).toString(), QStringLiteral("meta"));
    QVERIFY(dirPrev.value(QStringLiteral("subtitle")).toString().contains(QStringLiteral("FOLDER")));

    const QVariantMap txtPrev = engine.buildPreview(3);
    QCOMPARE(txtPrev.value(QStringLiteral("mode")).toString(), QStringLiteral("text"));
    QCOMPARE(txtPrev.value(QStringLiteral("textContent")).toString(), QStringLiteral("Snippet quick preview"));
  }

  void testMultipleCustomActionsPersistenceAndExecution() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    const QString rcPath = workDir.filePath(QStringLiteral("testrc"));

    QString addedActionId;
    {
      AppSettings settings(rcPath, false);
      // Fresh config seeds 4 disabled starter examples
      QCOMPARE(settings.customActions().size(), 4);
      QVERIFY(!settings.hasEnabledCustomActions());
      QCOMPARE(settings.enabledCustomActions().size(), 0);

      // Enable the first preset
      settings.setCustomActionEnabled(0, true);
      QVERIFY(settings.hasEnabledCustomActions());
      QCOMPARE(settings.enabledCustomActions().size(), 1);

      // Add a custom action and verify it is enabled
      settings.addCustomAction(
        QStringLiteral("Echo Link"),
        QStringLiteral("echo https://example.org/upload"),
        true
      );
      QCOMPARE(settings.customActions().size(), 5);
      QCOMPARE(settings.enabledCustomActions().size(), 2);
      addedActionId = settings.customActions().last().toMap().value(QStringLiteral("id")).toString();
      QVERIFY(!addedActionId.isEmpty());
    }

    // Reload from disk and run the specific added action by ID
    {
      AppSettings reloaded(rcPath, false);
      QCOMPARE(reloaded.customActions().size(), 5);
      QCOMPARE(reloaded.enabledCustomActions().size(), 2);

      ShelfModel model(workDir.filePath(QStringLiteral("staging")));
      QVERIFY(model.addText(QStringLiteral("hello custom action")));

      ActionEngine engine(&model, &reloaded);
      QSignalSpy finishedSpy(&engine, &ActionEngine::customActionFinished);

      engine.runCustomActionById(addedActionId);
      QVERIFY(finishedSpy.wait(4000));
      QCOMPARE(finishedSpy.count(), 1);
      QCOMPARE(finishedSpy.at(0).at(0).toBool(), true);
      QCOMPARE(finishedSpy.at(0).at(1).toString(), QStringLiteral("https://example.org/upload"));

      // Removing and disabling clears enabledCustomActions
      reloaded.removeCustomAction(4);
      reloaded.setCustomActionEnabled(0, false);
      QVERIFY(!reloaded.hasEnabledCustomActions());
    }
  }

  void testHardenedCustomActionsPort() {
    // 1. Single-pass %F/%f expansion (literal %f inside a filename must NOT re-expand)
    const QString expanded = ActionEngine::expandCommandTemplate(
      QStringLiteral("echo %F -- %f"),
      {QStringLiteral("'/tmp/a%fb.txt'"), QStringLiteral("'/tmp/c.txt'")}
    );
    QCOMPARE(expanded, QStringLiteral("echo '/tmp/a%fb.txt' '/tmp/c.txt' -- '/tmp/a%fb.txt'"));

    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    const QString rcPath = workDir.filePath(QStringLiteral("testrc"));
    AppSettings settings(rcPath, false);

    // 2. Per-file JSON storage + metadata (iconKey, matchRegex, outputBehavior)
    settings.addCustomAction(
      QStringLiteral("Env Check"),
      QStringLiteral("printf '%s' \"$KDROPSHELF_FILE\""),
      true,
      QStringLiteral("security-high"),
      QStringLiteral("\\.txt$"),
      QStringLiteral("copy")
    );
    const QString id = settings.customActions().last().toMap().value(QStringLiteral("id")).toString();
    QVERIFY(QFile::exists(settings.customActionsDir() + QLatin1Char('/') + id + QStringLiteral(".json")));

    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    const QString txtFile = workDir.filePath(QStringLiteral("note.txt"));
    QFile f(txtFile);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("hi");
    f.close();
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(txtFile)}), 1);

    ActionEngine engine(&model, &settings);
    QVERIFY(engine.customActionMatchesShelf(id));

    const QVariantMap testRes = engine.testCustomAction(
      QStringLiteral("\\.txt$"),
      QStringLiteral("printf '%s' \"$KDROPSHELF_FILE\""),
      txtFile
    );
    QVERIFY(testRes.value(QStringLiteral("ok")).toBool());
    QVERIFY(testRes.value(QStringLiteral("regexValid")).toBool());
    QVERIFY(testRes.value(QStringLiteral("regexMatched")).toBool());
    QCOMPARE(testRes.value(QStringLiteral("stdout")).toString(), txtFile);

    const QVariantMap badRegex = engine.testCustomAction(
      QStringLiteral("[invalid"),
      QStringLiteral("echo ok"),
      txtFile
    );
    QVERIFY(!badRegex.value(QStringLiteral("regexValid")).toBool());
  }

  void testCombineImagesToPdf() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString widePath = workDir.filePath(QStringLiteral("slide-wide.png"));
    QImage wide(640, 320, QImage::Format_RGB32);
    wide.fill(Qt::darkBlue);
    QVERIFY(wide.save(widePath, "PNG"));

    const QString tallPath = workDir.filePath(QStringLiteral("page-tall.png"));
    QImage tall(320, 640, QImage::Format_RGB32);
    tall.fill(Qt::darkGreen);
    QVERIFY(tall.save(tallPath, "PNG"));

    const QString txtPath = workDir.filePath(QStringLiteral("notes.txt"));
    QFile tf(txtPath);
    QVERIFY(tf.open(QIODevice::WriteOnly));
    tf.write("keep me");
    tf.close();

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({
      QUrl::fromLocalFile(widePath),
      QUrl::fromLocalFile(txtPath),
      QUrl::fromLocalFile(tallPath)
    }), 3);

    ActionEngine engine(&model, &settings);

    // Combine all staged images into one PDF, leaving non-image items intact
    const QString combinedPdf = engine.combineImagesToPdf(-1);
    QVERIFY(!combinedPdf.isEmpty());
    QVERIFY(QFileInfo::exists(combinedPdf));
    QVERIFY(combinedPdf.endsWith(QStringLiteral(".pdf")));
    {
      QFile pf(combinedPdf);
      QVERIFY(pf.open(QIODevice::ReadOnly));
      QVERIFY(pf.read(5).startsWith("%PDF-"));
    }

    QCOMPARE(model.count(), 2);
    QCOMPARE(model.items().at(0).localPath, combinedPdf);
    QCOMPARE(model.items().at(1).localPath, txtPath);
    QVERIFY(!model.hasImages());

    // Single-image export replaces just that image with <baseName>.pdf
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(widePath)}), 1);
    QCOMPARE(model.count(), 3);
    const QString singlePdf = engine.combineImagesToPdf(2);
    QVERIFY(QFileInfo::exists(singlePdf));
    QCOMPARE(QFileInfo(singlePdf).fileName(), QStringLiteral("slide-wide.pdf"));
    QCOMPARE(model.count(), 3);
    QCOMPARE(model.items().at(2).localPath, singlePdf);
  }

  void testActionsRespectSelection() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString f1 = workDir.filePath(QStringLiteral("a.txt"));
    const QString f2 = workDir.filePath(QStringLiteral("b.txt"));
    const QString f3 = workDir.filePath(QStringLiteral("c.txt"));
    for (const QString &p : {f1, f2, f3}) {
      QFile f(p);
      QVERIFY(f.open(QIODevice::WriteOnly));
      f.write("data");
      f.close();
    }

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    settings.setPathCopyFormat(QStringLiteral("newline"));

    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({
      QUrl::fromLocalFile(f1),
      QUrl::fromLocalFile(f2),
      QUrl::fromLocalFile(f3)
    }), 3);

    // Select only indices 0 and 2
    model.selectSingle(0);
    model.toggleSelect(2);
    QCOMPARE(model.selectedCount(), 2);

    ActionEngine engine(&model, &settings);
    engine.copyPaths();
    QClipboard *cb = QGuiApplication::clipboard();
    QVERIFY(cb != nullptr);
    QCOMPARE(cb->text(), QStringLiteral("%1\n%2").arg(f1, f3));

    // Materialize effective paths returns only the 2 selected files
    const QStringList eff = model.materializeEffectiveToLocalPaths();
    QCOMPARE(eff, QStringList({f1, f3}));
  }

  void testClipboardWatchFirstCopyAndRecopyAfterClear() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    ActionEngine engine(&model, &settings);

    QClipboard *cb = QGuiApplication::clipboard();
    QVERIFY(cb != nullptr);

    // Pre-existing clipboard at startup / toggle-on must not auto-stage
    cb->setText(QStringLiteral("preexisting clipboard text"));
    engine.syncObservedClipboardKey();
    QCOMPARE(engine.stageClipboardFromWatch(), 0);
    QCOMPARE(model.count(), 0);

    // First new external copy stages immediately
    cb->setText(QStringLiteral("first copy payload"));
    QCOMPARE(engine.stageClipboardFromWatch(), 1);
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.rawTextAt(0), QStringLiteral("first copy payload"));

    // Duplicate watch trigger while item is already staged does not duplicate
    QCOMPARE(engine.stageClipboardFromWatch(), 0);
    QCOMPARE(model.count(), 1);

    // Explicit paste (Meta+Shift+V) reports non-error "Already on shelf"
    QSignalSpy toastSpy(&engine, &ActionEngine::toastMessage);
    QCOMPARE(engine.pasteClipboard(false), 0);
    QCOMPARE(toastSpy.count(), 1);
    QCOMPARE(toastSpy.at(0).at(0).toString(), QStringLiteral("Already on shelf"));
    QCOMPARE(toastSpy.at(0).at(1).toBool(), false);

    // Clearing the shelf allows re-copying the exact same content to stage again
    model.clear();
    QCOMPARE(model.count(), 0);
    cb->setText(QStringLiteral("first copy payload"));
    QCOMPARE(engine.stageClipboardFromWatch(), 1);
    QCOMPARE(model.count(), 1);
  }

  void testClipboardRawImageAndUriListMime() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());

    const QString filePath = workDir.filePath(QStringLiteral("staged.txt"));
    QFile f(filePath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("uri list payload");
    f.close();

    AppSettings settings(workDir.filePath(QStringLiteral("testrc")), false);
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    ActionEngine engine(&model, &settings);

    QClipboard *cb = QGuiApplication::clipboard();
    QVERIFY(cb != nullptr);

    // Raw Wayland-style image/png offer (without QImage / application/x-qt-image)
    QImage sampleImg(64, 48, QImage::Format_RGB32);
    sampleImg.fill(Qt::darkMagenta);
    QByteArray pngBytes;
    QBuffer buf(&pngBytes);
    QVERIFY(buf.open(QIODevice::WriteOnly));
    QVERIFY(sampleImg.save(&buf, "PNG"));
    buf.close();

    auto *imgMime = new QMimeData();
    imgMime->setData(QStringLiteral("image/png"), pngBytes);
    cb->setMimeData(imgMime);

    QCOMPARE(engine.stageClipboardFromWatch(), 1);
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.items().at(0).kind, QStringLiteral("image"));

    // Repeating paste for the identical image deduplicates by pixel content hash
    QSignalSpy toastSpy(&engine, &ActionEngine::toastMessage);
    QCOMPARE(engine.pasteClipboard(false), 0);
    QCOMPARE(model.count(), 1);
    QCOMPARE(toastSpy.count(), 1);
    QCOMPARE(toastSpy.at(0).at(0).toString(), QStringLiteral("Already on shelf"));
    QCOMPARE(toastSpy.at(0).at(1).toBool(), false);

    // Raw text/uri-list offer stages as a local file item, not plain text
    auto *uriMime = new QMimeData();
    const QByteArray uriBytes = QUrl::fromLocalFile(filePath).toEncoded() + "\r\n";
    uriMime->setData(QStringLiteral("text/uri-list"), uriBytes);
    uriMime->setText(filePath);
    cb->setMimeData(uriMime);

    QCOMPARE(engine.stageClipboardFromWatch(), 1);
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.items().at(1).kind, QStringLiteral("file"));
    QCOMPARE(model.items().at(1).localPath, QFileInfo(filePath).canonicalFilePath());
  }

  void testKdeConnectModeAndAutoFirstShare() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    const QString rcPath = workDir.filePath(QStringLiteral("testrc"));

    AppSettings settings(rcPath, false);
    QCOMPARE(settings.kdeConnectMode(), QStringLiteral("picker"));
    settings.setKdeConnectMode(QStringLiteral("auto-first"));
    QCOMPARE(settings.kdeConnectMode(), QStringLiteral("auto-first"));
    settings.setKdeConnectMode(QStringLiteral("invalid-value"));
    QCOMPARE(settings.kdeConnectMode(), QStringLiteral("auto-first"));

    const QString binDir = workDir.filePath(QStringLiteral("bin"));
    QVERIFY(QDir().mkpath(binDir));
    const QString logPath = workDir.filePath(QStringLiteral("kdeconnect.log"));
    const QString devicesFile = workDir.filePath(QStringLiteral("devices.txt"));
    const QString fakeCli = QDir(binDir).filePath(QStringLiteral("kdeconnect-cli"));
    {
      QFile script(fakeCli);
      QVERIFY(script.open(QIODevice::WriteOnly | QIODevice::Text));
      const QByteArray scriptBody = QByteArray(
        "#!/bin/sh\n"
        "if [ \"$1\" = \"-a\" ]; then\n"
        "  cat \""
      ) + devicesFile.toUtf8() + QByteArray(
        "\" 2>/dev/null || true\n"
        "  exit 0\n"
        "fi\n"
        "printf '%s\\n' \"$*\" >> \""
      ) + logPath.toUtf8() + QByteArray("\"\n");
      script.write(scriptBody);
      script.close();
      QVERIFY(script.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    }

    const QByteArray oldPath = qgetenv("PATH");
    const QByteArray newPath = binDir.toUtf8() + QByteArray(":") + oldPath;
    qputenv("PATH", newPath);
    auto restorePath = qScopeGuard([&]() { qputenv("PATH", oldPath); });

    const QString sampleFile = workDir.filePath(QStringLiteral("note.txt"));
    {
      QFile f(sampleFile);
      QVERIFY(f.open(QIODevice::WriteOnly));
      f.write("share me");
    }

    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QCOMPARE(model.addUrls({QUrl::fromLocalFile(sampleFile)}), 1);

    ActionEngine engine(&model, &settings);
    QSignalSpy toastSpy(&engine, &ActionEngine::toastMessage);

    // 1. No reachable devices -> live refresh finishes and emits error toast
    engine.shareViaKdeConnect();
    QVERIFY(toastSpy.wait(4000));
    QCOMPARE(toastSpy.count(), 1);
    QCOMPARE(toastSpy.at(0).at(0).toString(), QStringLiteral("No reachable KDE Connect devices"));
    QCOMPARE(toastSpy.at(0).at(1).toBool(), true);
    toastSpy.clear();

    // 2. Reachable device appears -> live refresh auto-sends to first device
    {
      QFile df(devicesFile);
      QVERIFY(df.open(QIODevice::WriteOnly | QIODevice::Text));
      df.write("dev-phone-1 Pixel Phone\ndev-tab-2 Tablet\n");
    }

    engine.shareViaKdeConnect();
    QVERIFY(toastSpy.wait(4000));
    QCOMPARE(toastSpy.count(), 1);
    QCOMPARE(toastSpy.at(0).at(0).toString(), QStringLiteral("Sent 1 item(s) to Pixel Phone"));
    QCOMPARE(toastSpy.at(0).at(1).toBool(), false);
  }
};

QTEST_MAIN(TestActionEngine)
#include "test_action_engine.moc"
