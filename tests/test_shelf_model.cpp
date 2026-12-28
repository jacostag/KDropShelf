#include "ShelfModel.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QMimeData>
#include <QSignalSpy>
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

  void testTextDragDoesNotCreateTempFile() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    const QString stagingDir = workDir.filePath(QStringLiteral("staging"));

    ShelfModel model(stagingDir);
    QVERIFY(model.addText(QStringLiteral("First pasted snippet")));
    QVERIFY(model.addText(QStringLiteral("Second pasted snippet")));

    std::unique_ptr<QMimeData> singleMime(model.buildMimeDataForIndex(0));
    QVERIFY(singleMime != nullptr);
    QVERIFY(singleMime->hasText());
    QCOMPARE(singleMime->text(), QStringLiteral("First pasted snippet"));
    QVERIFY(!singleMime->hasUrls());

    std::unique_ptr<QMimeData> allMime(model.buildMimeDataForAll());
    QVERIFY(allMime != nullptr);
    QVERIFY(allMime->hasText());
    QCOMPARE(allMime->text(), QStringLiteral("First pasted snippet\nSecond pasted snippet"));
    QVERIFY(!allMime->hasUrls());

    // Dragging plain text must never create temp files or staging directory
    QVERIFY(!QDir(stagingDir).exists());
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

      // Web URL drags with both URL and text, no temp file
      std::unique_ptr<QMimeData> urlMime(model.buildMimeDataForIndex(1));
      QVERIFY(urlMime->hasUrls());
      QCOMPARE(urlMime->urls(), QList<QUrl>{QUrl(QStringLiteral("https://kde.org/plasma-desktop"))});
      QCOMPARE(urlMime->text(), QStringLiteral("https://kde.org/plasma-desktop"));

      // Archive/KDE Connect materialization still produces 3 files
      const QStringList paths = model.materializeEffectiveToLocalPaths();
      QCOMPARE(paths.size(), 3);
      for (const QString &p : paths) {
        QVERIFY2(QFile::exists(p), qPrintable(p));
      }

      // Even after materialization, dragging the text snippet sends only plain text
      std::unique_ptr<QMimeData> textMime(model.buildMimeDataForIndex(0));
      QVERIFY(textMime->hasText());
      QCOMPARE(textMime->text(), QStringLiteral("Quick note snippet"));
      QVERIFY(!textMime->hasUrls());

      // Mixed drag-all includes only real files and web URLs in text/uri-list (not temp snippet)
      std::unique_ptr<QMimeData> mime(model.buildMimeDataForAll());
      QVERIFY(mime->hasUrls());
      QCOMPARE(mime->urls().size(), 2);
      QVERIFY(mime->hasText());
      QVERIFY(mime->text().contains(QStringLiteral("Quick note snippet")));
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

  void testDragModeResolutionAndPostDragCleanup() {
    QCOMPARE(ShelfModel::resolveDefaultDropAction(false, false), Qt::CopyAction);
    QCOMPARE(ShelfModel::resolveDefaultDropAction(false, true), Qt::MoveAction);
    QCOMPARE(ShelfModel::resolveDefaultDropAction(true, false), Qt::MoveAction);
    QCOMPARE(ShelfModel::resolveDefaultDropAction(true, true), Qt::CopyAction);

    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QVERIFY(model.addText(QStringLiteral("first")));
    QVERIFY(model.addText(QStringLiteral("second")));
    QVERIFY(model.addText(QStringLiteral("third")));
    QCOMPARE(model.count(), 3);

    // Ignored drop keeps everything
    model.handleDragCompleted(Qt::IgnoreAction, -1, true);
    QCOMPARE(model.count(), 3);

    // Copy with autoClear=false keeps everything
    model.handleDragCompleted(Qt::CopyAction, -1, false);
    QCOMPARE(model.count(), 3);

    // Copy single item with autoClear=true removes only that item
    model.handleDragCompleted(Qt::CopyAction, 1, true);
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.items().at(0).rawText, QStringLiteral("first"));
    QCOMPARE(model.items().at(1).rawText, QStringLiteral("third"));

    // Move single item always removes it even with autoClear=false
    model.handleDragCompleted(Qt::MoveAction, 0, false);
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.items().at(0).rawText, QStringLiteral("third"));

    // Copy all with autoClear=true clears remaining items
    model.handleDragCompleted(Qt::CopyAction, -1, true);
    QCOMPARE(model.count(), 0);
  }

  void testUpdateTextSnippet() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));
    QVERIFY(model.addText(QStringLiteral("Original text")));
    QCOMPARE(model.rawTextAt(0), QStringLiteral("Original text"));

    // Materialize once, then edit text — stale temp file should be cleared
    const QStringList beforePaths = model.materializeEffectiveToLocalPaths();
    QCOMPARE(beforePaths.size(), 1);
    QVERIFY(QFile::exists(beforePaths.first()));

    QVERIFY(model.updateTextAt(0, QStringLiteral("Updated multi-line\nsnippet content")));
    QCOMPARE(model.rawTextAt(0), QStringLiteral("Updated multi-line\nsnippet content"));
    QVERIFY(!QFile::exists(beforePaths.first()));

    // Empty/whitespace edit should be rejected
    QVERIFY(!model.updateTextAt(0, QStringLiteral("   ")));
  }

  void testMultiSelectAndDragSubset() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));

    QVERIFY(model.addText(QStringLiteral("Item A")));
    QVERIFY(model.addText(QStringLiteral("Item B")));
    QVERIFY(model.addText(QStringLiteral("Item C")));
    QVERIFY(model.addText(QStringLiteral("Item D")));
    QCOMPARE(model.selectedCount(), 0);
    QCOMPARE(model.effectiveTargetIndices(), QVector<int>({0, 1, 2, 3}));

    // Single select + Ctrl-toggle
    model.selectSingle(0);
    QCOMPARE(model.selectedCount(), 1);
    QVERIFY(model.isSelected(0));
    model.toggleSelect(2);
    QCOMPARE(model.selectedCount(), 2);
    QCOMPARE(model.selectedIndices(), QVector<int>({0, 2}));
    QCOMPARE(model.effectiveTargetIndices(), QVector<int>({0, 2}));

    // Build MIME data for selected subset
    std::unique_ptr<QMimeData> subsetMime(model.buildMimeDataForIndices(model.selectedIndices()));
    QCOMPARE(subsetMime->text(), QStringLiteral("Item A\nItem C"));

    // Shift-range select from anchor (2) to 3
    model.selectRange(3);
    QCOMPARE(model.selectedIndices(), QVector<int>({2, 3}));

    // Select all & clear
    model.selectAll();
    QCOMPARE(model.selectedCount(), 4);
    model.clearSelection();
    QCOMPARE(model.selectedCount(), 0);

    // Move-drag on selected subset (-2) removes only selected items
    model.selectSingle(1);
    model.toggleSelect(3);
    model.handleDragCompleted(Qt::MoveAction, -2, false);
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.selectedCount(), 0);
    QCOMPARE(model.rawTextAt(0), QStringLiteral("Item A"));
    QCOMPARE(model.rawTextAt(1), QStringLiteral("Item C"));
  }

  void testUndoClearAndRemove() {
    QTemporaryDir workDir;
    QVERIFY(workDir.isValid());
    ShelfModel model(workDir.filePath(QStringLiteral("staging")));

    const QString realFile = workDir.filePath(QStringLiteral("doc.txt"));
    {
      QFile f(realFile);
      QVERIFY(f.open(QIODevice::WriteOnly));
      f.write("hello");
    }
    QImage clipImg(64, 64, QImage::Format_RGB32);
    clipImg.fill(Qt::darkCyan);

    QCOMPARE(model.addUrls({QUrl::fromLocalFile(realFile)}), 1);
    QVERIFY(model.addText(QStringLiteral("Keep snippet")));
    QVERIFY(model.addImage(clipImg, QStringLiteral("clip.png")));
    QCOMPARE(model.count(), 3);
    const QString tempImgPath = model.items().at(2).localPath;
    QVERIFY(QFile::exists(tempImgPath));

    QSignalSpy undoSpy(&model, &ShelfModel::itemsRemovedForUndo);

    // Clear all -> temp image preserved for 1-step undo
    model.clear();
    QCOMPARE(model.count(), 0);
    QVERIFY(model.canUndo());
    QCOMPARE(undoSpy.count(), 1);
    QCOMPARE(undoSpy.at(0).at(0).toInt(), 3);
    QCOMPARE(undoSpy.at(0).at(1).toBool(), true);
    QVERIFY(QFile::exists(tempImgPath));

    // Undo restores all 3 items in original order
    QVERIFY(model.undoLastRemoval());
    QCOMPARE(model.count(), 3);
    QVERIFY(!model.canUndo());

    // itemInfoAt exposes deck card metadata cleanly
    const QVariantMap imgInfo = model.itemInfoAt(2);
    QCOMPARE(imgInfo.value(QStringLiteral("kind")).toString(), QStringLiteral("image"));
    QVERIFY(imgInfo.value(QStringLiteral("hasThumbnail")).toBool());
    QVERIFY(imgInfo.value(QStringLiteral("thumbnailUrl")).toString().startsWith(QStringLiteral("image://shelfthumb/")));
    QVERIFY(model.itemInfoAt(99).isEmpty());
    QCOMPARE(model.items().at(0).localPath, realFile);
    QCOMPARE(model.rawTextAt(1), QStringLiteral("Keep snippet"));
    QCOMPARE(model.items().at(2).localPath, tempImgPath);
    QVERIFY(QFile::exists(tempImgPath));

    // Multi-selected removeSelected() restores in one undo step
    model.selectSingle(0);
    model.toggleSelect(2);
    model.removeSelected();
    QCOMPARE(model.count(), 1);
    QVERIFY(model.canUndo());
    QVERIFY(model.undoLastRemoval());
    QCOMPARE(model.count(), 3);
    QVERIFY(!model.canUndo());

    // Undo snapshot expires automatically after timeout and cleans up temp files
    model.setUndoExpireMs(40);
    model.clear();
    QVERIFY(model.canUndo());
    QVERIFY(QFile::exists(tempImgPath));
    QTRY_VERIFY_WITH_TIMEOUT(!model.canUndo(), 2000);
    QVERIFY(!QFile::exists(tempImgPath));
  }
};

QTEST_MAIN(TestShelfModel)
#include "test_shelf_model.moc"
