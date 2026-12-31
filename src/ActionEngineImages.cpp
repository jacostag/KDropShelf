#include "ActionEngine.h"

#include "ShelfModel.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>

bool ActionEngine::webpSupported() const {
  return QImageWriter::supportedImageFormats().contains(QByteArrayLiteral("webp"));
}

int ActionEngine::processImages(const QString &operation, int targetIndex) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("No images on shelf"), true);
    return 0;
  }

  const QString op = operation.toLower();
  if (op == QStringLiteral("webp") && !webpSupported()) {
    Q_EMIT toastMessage(QStringLiteral("WebP format plugin not installed"), true);
    return 0;
  }

  QVector<int> indices;
  if (targetIndex >= 0 && targetIndex < m_model->count()) {
    if (m_model->items().at(targetIndex).kind == QStringLiteral("image")) {
      indices.push_back(targetIndex);
    }
  } else {
    for (int i : m_model->effectiveTargetIndices()) {
      if (m_model->items().at(i).kind == QStringLiteral("image")) {
        indices.push_back(i);
      }
    }
  }

  if (indices.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No images to process"), true);
    return 0;
  }

  const QString tempDir = m_model->ensureTempDir();
  int processed = 0;
  qint64 bytesBefore = 0;
  qint64 bytesAfter = 0;

  for (int idx : indices) {
    const ShelfItem &item = m_model->items().at(idx);
    if (item.localPath.isEmpty()) {
      continue;
    }

    QImageReader reader(item.localPath);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull()) {
      continue;
    }

    bytesBefore += item.sizeBytes;

    QFileInfo srcInfo(item.localPath);
    const QString baseName = srcInfo.completeBaseName().isEmpty()
                               ? QStringLiteral("image")
                               : srcInfo.completeBaseName();

    QByteArray outFormat;
    QString outExt;
    QString tag;
    int quality = -1;

    if (op == QStringLiteral("png")) {
      outFormat = QByteArrayLiteral("PNG");
      outExt = QStringLiteral("png");
    } else if (op == QStringLiteral("jpeg") || op == QStringLiteral("jpg")) {
      outFormat = QByteArrayLiteral("JPEG");
      outExt = QStringLiteral("jpg");
      quality = 88;
    } else if (op == QStringLiteral("webp")) {
      outFormat = QByteArrayLiteral("WEBP");
      outExt = QStringLiteral("webp");
      quality = 86;
    } else if (op == QStringLiteral("shrink")) {
      constexpr int kMaxDim = 1600;
      if (img.width() > kMaxDim || img.height() > kMaxDim) {
        img = img.scaled(kMaxDim, kMaxDim, Qt::KeepAspectRatio, Qt::SmoothTransformation);
      }
      tag = QStringLiteral("-shrunk");
      if (img.hasAlphaChannel()) {
        outFormat = QByteArrayLiteral("PNG");
        outExt = QStringLiteral("png");
      } else {
        outFormat = QByteArrayLiteral("JPEG");
        outExt = QStringLiteral("jpg");
        quality = 82;
      }
    } else if (op == QStringLiteral("strip-exif")) {
      tag = QStringLiteral("-clean");
      const QString srcSuffix = srcInfo.suffix().toLower();
      if (srcSuffix == QStringLiteral("jpg") || srcSuffix == QStringLiteral("jpeg")) {
        outFormat = QByteArrayLiteral("JPEG");
        outExt = QStringLiteral("jpg");
        quality = 92;
      } else if (srcSuffix == QStringLiteral("webp") && webpSupported()) {
        outFormat = QByteArrayLiteral("WEBP");
        outExt = QStringLiteral("webp");
        quality = 90;
      } else {
        outFormat = QByteArrayLiteral("PNG");
        outExt = QStringLiteral("png");
      }
    } else {
      continue;
    }

    if (outFormat == QByteArrayLiteral("JPEG") && img.hasAlphaChannel()) {
      QImage flat(img.size(), QImage::Format_RGB32);
      flat.fill(Qt::white);
      QPainter painter(&flat);
      painter.drawImage(0, 0, img);
      painter.end();
      img = flat;
    }

    QString outPath = QDir(tempDir).filePath(QStringLiteral("%1%2.%3").arg(baseName, tag, outExt));
    int suffix = 1;
    while (QFileInfo::exists(outPath)) {
      outPath = QDir(tempDir).filePath(
        QStringLiteral("%1%2-%3.%4").arg(baseName, tag).arg(suffix++).arg(outExt)
      );
    }

    QImageWriter writer(outPath, outFormat);
    if (quality >= 0) {
      writer.setQuality(quality);
    }
    if (!writer.write(img)) {
      continue;
    }

    bytesAfter += QFileInfo(outPath).size();
    if (m_model->replaceItemWithTempFile(idx, outPath)) {
      ++processed;
    }
  }

  if (processed == 0) {
    Q_EMIT toastMessage(QStringLiteral("Image processing failed"), true);
    return 0;
  }

  if (op == QStringLiteral("shrink")) {
    Q_EMIT toastMessage(
      QStringLiteral("Shrunk %1 image(s): %2 → %3")
        .arg(processed)
        .arg(ShelfModel::formatByteSize(bytesBefore), ShelfModel::formatByteSize(bytesAfter)),
      false
    );
  } else if (op == QStringLiteral("strip-exif")) {
    Q_EMIT toastMessage(QStringLiteral("Stripped EXIF from %1 image(s)").arg(processed), false);
  } else {
    Q_EMIT toastMessage(
      QStringLiteral("Converted %1 image(s) to %2").arg(processed).arg(op.toUpper()),
      false
    );
  }
  return processed;
}

QString ActionEngine::combineImagesToPdf(int targetIndex) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("No images on shelf"), true);
    return {};
  }

  QVector<int> indices;
  if (targetIndex >= 0 && targetIndex < m_model->count()) {
    if (m_model->items().at(targetIndex).kind == QStringLiteral("image")) {
      indices.push_back(targetIndex);
    }
  } else {
    for (int i : m_model->effectiveTargetIndices()) {
      if (m_model->items().at(i).kind == QStringLiteral("image")) {
        indices.push_back(i);
      }
    }
  }

  if (indices.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No images to export as PDF"), true);
    return {};
  }

  QVector<QImage> images;
  QVector<int> validIndices;
  images.reserve(indices.size());
  validIndices.reserve(indices.size());
  for (int idx : indices) {
    const ShelfItem &item = m_model->items().at(idx);
    if (item.localPath.isEmpty()) {
      continue;
    }
    QImageReader reader(item.localPath);
    reader.setAutoTransform(true);
    const QImage img = reader.read();
    if (!img.isNull()) {
      images.push_back(img);
      validIndices.push_back(idx);
    }
  }

  if (images.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("Failed to read staged image(s)"), true);
    return {};
  }

  const QString tempDir = m_model->ensureTempDir();
  QString baseName;
  if (validIndices.size() == 1) {
    const QFileInfo srcInfo(m_model->items().at(validIndices.first()).localPath);
    baseName = srcInfo.completeBaseName().isEmpty()
                 ? QStringLiteral("image")
                 : srcInfo.completeBaseName();
  } else {
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    baseName = QStringLiteral("images-%1").arg(stamp);
  }

  QString outPath = QDir(tempDir).filePath(QStringLiteral("%1.pdf").arg(baseName));
  int suffix = 1;
  while (QFileInfo::exists(outPath)) {
    outPath = QDir(tempDir).filePath(QStringLiteral("%1-%2.pdf").arg(baseName).arg(suffix++));
  }

  {
    QPdfWriter writer(outPath);
    writer.setCreator(QStringLiteral("KDropShelf"));
    writer.setTitle(baseName);
    writer.setResolution(150);

    const auto layoutForImage = [](const QImage &img) {
      const auto orientation = img.width() > img.height()
                                 ? QPageLayout::Landscape
                                 : QPageLayout::Portrait;
      return QPageLayout(QPageSize(QPageSize::Letter),
                         orientation,
                         QMarginsF(12.0, 12.0, 12.0, 12.0),
                         QPageLayout::Millimeter);
    };

    writer.setPageLayout(layoutForImage(images.first()));

    QPainter painter;
    if (!painter.begin(&writer)) {
      Q_EMIT toastMessage(QStringLiteral("Failed to create PDF file"), true);
      return {};
    }
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    for (int i = 0; i < images.size(); ++i) {
      if (i > 0) {
        writer.setPageLayout(layoutForImage(images.at(i)));
        writer.newPage();
      }

      const QRect pageRect = painter.viewport();
      const QSize scaled = images.at(i).size().scaled(pageRect.size(), Qt::KeepAspectRatio);
      const QRect targetRect(
        pageRect.x() + (pageRect.width() - scaled.width()) / 2,
        pageRect.y() + (pageRect.height() - scaled.height()) / 2,
        scaled.width(),
        scaled.height()
      );
      painter.drawImage(targetRect, images.at(i));
    }

    painter.end();
  }

  if (!QFileInfo::exists(outPath) || QFileInfo(outPath).size() <= 0) {
    Q_EMIT toastMessage(QStringLiteral("Failed to write PDF file"), true);
    return {};
  }

  // Replace the first combined image with the PDF, then remove remaining combined images in reverse order.
  if (!m_model->replaceItemWithTempFile(validIndices.first(), outPath)) {
    Q_EMIT toastMessage(QStringLiteral("Failed to stage generated PDF"), true);
    return {};
  }
  for (int i = validIndices.size() - 1; i >= 1; --i) {
    m_model->removeAt(validIndices.at(i));
  }

  Q_EMIT toastMessage(
    QStringLiteral("Created %1 (%2 page%3)")
      .arg(QFileInfo(outPath).fileName())
      .arg(images.size())
      .arg(images.size() == 1 ? QString() : QStringLiteral("s")),
    false
  );
  return outPath;
}

QString ActionEngine::computeRenamedFileName(const QString &originalFileName,
                                             const QString &prefix,
                                             const QString &suffix,
                                             bool sequential,
                                             int seqIndex,
                                             int seqWidth,
                                             bool normalize) {
  const QFileInfo fi(originalFileName);
  QString base = fi.completeBaseName();
  QString ext = fi.suffix();

  if (normalize) {
    base = base.toLower();
    base.replace(QRegularExpression(QStringLiteral("[^a-z0-9._-]+")), QStringLiteral("-"));
    base.replace(QRegularExpression(QStringLiteral("-{2,}")), QStringLiteral("-"));
    base.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    ext = ext.toLower();
  }

  QString cleanPrefix = prefix.trimmed();
  QString cleanSuffix = suffix.trimmed();
  cleanPrefix.remove(QLatin1Char('/'));
  cleanSuffix.remove(QLatin1Char('/'));

  QString outBase;
  if (sequential) {
    const QString num = QString::number(seqIndex).rightJustified(seqWidth, QLatin1Char('0'));
    if (!cleanPrefix.isEmpty()) {
      outBase = cleanPrefix + QLatin1Char('-') + num + cleanSuffix;
    } else {
      outBase = (base.isEmpty() ? QStringLiteral("item") : base) + QLatin1Char('-') + num + cleanSuffix;
    }
  } else {
    outBase = cleanPrefix + (base.isEmpty() ? QStringLiteral("item") : base) + cleanSuffix;
  }

  if (outBase.isEmpty()) {
    outBase = QStringLiteral("item");
  }
  return ext.isEmpty() ? outBase : (outBase + QLatin1Char('.') + ext);
}

QString ActionEngine::previewBatchRename(const QString &prefix,
                                         const QString &suffix,
                                         bool sequential,
                                         bool normalize) const {
  if (!m_model || m_model->count() == 0) {
    return {};
  }
  const int width = m_model->count() >= 100 ? 3 : 2;
  for (const ShelfItem &item : m_model->items()) {
    if (!item.localPath.isEmpty()) {
      const QString orig = QFileInfo(item.localPath).fileName();
      return QStringLiteral("%1 → %2").arg(
        orig,
        computeRenamedFileName(orig, prefix, suffix, sequential, 1, width, normalize)
      );
    }
  }
  return QStringLiteral("No local files to rename");
}

int ActionEngine::batchRename(const QString &prefix,
                              const QString &suffix,
                              bool sequential,
                              bool normalize) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("Shelf is empty"), true);
    return 0;
  }

  QVector<int> fileIndices;
  for (int i = 0; i < m_model->count(); ++i) {
    const ShelfItem &item = m_model->items().at(i);
    if (!item.localPath.isEmpty() && QFileInfo(item.localPath).isFile()) {
      fileIndices.push_back(i);
    }
  }
  if (fileIndices.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No files to rename"), true);
    return 0;
  }

  const QString tempDir = m_model->ensureTempDir();
  const int width = fileIndices.size() >= 100 ? 3 : 2;
  int renamed = 0;

  for (int pos = 0; pos < fileIndices.size(); ++pos) {
    const int idx = fileIndices.at(pos);
    const ShelfItem &item = m_model->items().at(idx);
    const QFileInfo srcInfo(item.localPath);
    const QString targetName = computeRenamedFileName(
      srcInfo.fileName(), prefix, suffix, sequential, pos + 1, width, normalize
    );

    QString outPath = QDir(tempDir).filePath(targetName);
    if (outPath == item.localPath) {
      continue;
    }
    int collision = 1;
    while (QFileInfo::exists(outPath)) {
      const QFileInfo tf(targetName);
      const QString disambig = tf.suffix().isEmpty()
                                 ? QStringLiteral("%1-%2").arg(tf.completeBaseName()).arg(collision++)
                                 : QStringLiteral("%1-%2.%3").arg(tf.completeBaseName()).arg(collision++).arg(tf.suffix());
      outPath = QDir(tempDir).filePath(disambig);
    }

    if (QFile::copy(item.localPath, outPath) && m_model->replaceItemWithTempFile(idx, outPath)) {
      ++renamed;
    }
  }

  if (renamed > 0) {
    Q_EMIT toastMessage(QStringLiteral("Renamed %1 file(s)").arg(renamed), false);
  } else {
    Q_EMIT toastMessage(QStringLiteral("No filenames changed"), false);
  }
  return renamed;
}
