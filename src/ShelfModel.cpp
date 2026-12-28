#include "ShelfModel.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDrag>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonObject>
#include <QMimeDatabase>
#include <QPainter>
#include <QPixmap>
#include <QStandardPaths>
#include <QUuid>

namespace {

bool isArchiveMime(const QString &mimeType, const QString &suffix) {
  if (mimeType.contains(QStringLiteral("zip"))
      || mimeType.contains(QStringLiteral("tar"))
      || mimeType.contains(QStringLiteral("zstd"))
      || mimeType.contains(QStringLiteral("gzip"))
      || mimeType.contains(QStringLiteral("7z"))
      || mimeType.contains(QStringLiteral("archive"))) {
    return true;
  }
  const QString lower = suffix.toLower();
  return lower == QStringLiteral("zip") || lower == QStringLiteral("zst")
         || lower == QStringLiteral("gz") || lower == QStringLiteral("xz")
         || lower == QStringLiteral("tar") || lower == QStringLiteral("7z");
}

QPixmap makeDragBadgePixmap(const QString &text) {
  QPixmap pix(180, 44);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.setRenderHint(QPainter::Antialiasing, true);
  p.setBrush(QColor(35, 38, 41, 230));
  p.setPen(QPen(QColor(61, 174, 233, 220), 1.5));
  p.drawRoundedRect(pix.rect().adjusted(2, 2, -2, -2), 10, 10);
  p.setPen(QColor(239, 240, 241));
  p.drawText(pix.rect().adjusted(10, 0, -10, 0), Qt::AlignCenter, text);
  return pix;
}

} // namespace

int ShelfModel::s_globalNextId = 1;

ShelfModel::ShelfModel(const QString &tempBaseDir, QObject *parent)
  : QAbstractListModel(parent)
{
  if (!tempBaseDir.isEmpty()) {
    m_tempDirPath = tempBaseDir;
  } else {
    QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtimeDir.isEmpty()) {
      runtimeDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    }
    m_tempDirPath = QDir(runtimeDir).filePath(
      QStringLiteral("kdropshelf/%1").arg(QCoreApplication::applicationPid())
    );
  }

  m_undoExpireTimer.setSingleShot(true);
  m_undoExpireTimer.setInterval(60000);
  connect(&m_undoExpireTimer, &QTimer::timeout, this, &ShelfModel::discardUndoSnapshot);
}

ShelfModel::~ShelfModel() {
  m_undoExpireTimer.stop();
  discardUndoSnapshot();
  if (!m_tempDirPath.isEmpty()) {
    QDir dir(m_tempDirPath);
    if (dir.exists()) {
      dir.removeRecursively();
    }
  }
}

int ShelfModel::rowCount(const QModelIndex &parent) const {
  if (parent.isValid()) {
    return 0;
  }
  return m_items.size();
}

QVariant ShelfModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
    return {};
  }

  const ShelfItem &item = m_items.at(index.row());
  switch (role) {
    case NameRole:
      return item.name;
    case KindRole:
      return item.kind;
    case IconNameRole:
      return item.iconName;
    case FormattedSizeRole:
      return formatByteSize(item.sizeBytes);
    case HasThumbnailRole:
      return item.hasThumbnail;
    case ThumbnailUrlRole:
      return item.hasThumbnail
               ? QStringLiteral("image://shelfthumb/%1").arg(item.id)
               : QString();
    case SelectedRole:
      return m_selectedIndices.contains(index.row());
    default:
      return {};
  }
}

QHash<int, QByteArray> ShelfModel::roleNames() const {
  return {
    {NameRole, "name"},
    {KindRole, "kind"},
    {IconNameRole, "iconName"},
    {FormattedSizeRole, "formattedSize"},
    {HasThumbnailRole, "hasThumbnail"},
    {ThumbnailUrlRole, "thumbnailUrl"},
    {SelectedRole, "selected"},
  };
}

bool ShelfModel::hasImages() const {
  for (const ShelfItem &item : m_items) {
    if (item.kind == QStringLiteral("image")) {
      return true;
    }
  }
  return false;
}

qint64 ShelfModel::totalSizeBytes() const {
  qint64 total = 0;
  for (const ShelfItem &item : m_items) {
    total += item.sizeBytes;
  }
  return total;
}

QString ShelfModel::formattedTotalSize() const {
  return formatByteSize(totalSizeBytes());
}

QString ShelfModel::localPathForId(const QString &id) const {
  for (const ShelfItem &item : m_items) {
    if (item.id == id) {
      return item.localPath;
    }
  }
  return {};
}

bool ShelfModel::containsKey(const QString &dedupeKey) const {
  for (const ShelfItem &item : m_items) {
    if (item.dedupeKey == dedupeKey) {
      return true;
    }
  }
  return false;
}

bool ShelfModel::appendItem(ShelfItem item) {
  if (containsKey(item.dedupeKey)) {
    return false;
  }
  item.id = QStringLiteral("item-%1").arg(s_globalNextId++);
  const int row = m_items.size();
  beginInsertRows(QModelIndex(), row, row);
  m_items.push_back(std::move(item));
  endInsertRows();
  Q_EMIT countChanged();
  Q_EMIT totalSizeBytesChanged();
  return true;
}

QString ShelfModel::ensureTempDir() {
  QDir dir(m_tempDirPath);
  if (!dir.exists()) {
    dir.mkpath(QStringLiteral("."));
  }
  return m_tempDirPath;
}

int ShelfModel::addUrls(const QList<QUrl> &urls) {
  QMimeDatabase mimeDb;
  int added = 0;

  for (const QUrl &url : urls) {
    if (!url.isValid()) {
      continue;
    }

    if (url.isLocalFile()) {
      const QString localPath = url.toLocalFile();
      QFileInfo info(localPath);
      if (!info.exists()) {
        continue;
      }

      const QString canonical = info.canonicalFilePath().isEmpty()
                                  ? info.absoluteFilePath()
                                  : info.canonicalFilePath();
      const QMimeType mime = mimeDb.mimeTypeForFile(info);

      ShelfItem item;
      item.name = info.fileName().isEmpty() ? canonical : info.fileName();
      item.localPath = canonical;
      item.url = QUrl::fromLocalFile(canonical);
      item.mimeType = mime.name();
      item.iconName = mime.iconName().isEmpty() ? QStringLiteral("application-octet-stream") : mime.iconName();
      item.sizeBytes = info.isDir() ? 0 : info.size();
      item.dedupeKey = QStringLiteral("file:%1").arg(canonical);

      if (info.isDir()) {
        item.kind = QStringLiteral("folder");
        item.iconName = QStringLiteral("folder");
      } else if (mime.name().startsWith(QStringLiteral("image/"))) {
        item.kind = QStringLiteral("image");
        item.hasThumbnail = true;
      } else if (isArchiveMime(mime.name(), info.suffix())) {
        item.kind = QStringLiteral("archive");
      } else {
        item.kind = QStringLiteral("file");
      }

      if (appendItem(std::move(item))) {
        ++added;
      }
    } else {
      const QString urlStr = url.toString();
      ShelfItem item;
      item.name = url.host().isEmpty() ? urlStr : QStringLiteral("%1%2").arg(url.host(), url.path());
      if (item.name.size() > 64) {
        item.name = item.name.left(61) + QStringLiteral("...");
      }
      item.kind = QStringLiteral("url");
      item.url = url;
      item.rawText = urlStr;
      item.mimeType = QStringLiteral("text/uri-list");
      item.iconName = QStringLiteral("text-html");
      item.sizeBytes = urlStr.toUtf8().size();
      item.dedupeKey = QStringLiteral("url:%1").arg(urlStr);

      if (appendItem(std::move(item))) {
        ++added;
      }
    }
  }

  return added;
}

int ShelfModel::addUriStrings(const QStringList &uris) {
  QList<QUrl> urls;
  urls.reserve(uris.size());
  for (const QString &entry : uris) {
    const QString trimmed = entry.trimmed();
    if (trimmed.isEmpty()) {
      continue;
    }
    const QUrl parsed = QUrl::fromUserInput(trimmed, QDir::currentPath(), QUrl::AssumeLocalFile);
    if (parsed.isValid()) {
      urls.push_back(parsed);
    }
  }
  return addUrls(urls);
}

bool ShelfModel::addText(const QString &text) {
  const QString trimmed = text.trimmed();
  if (trimmed.isEmpty()) {
    return false;
  }

  // If the text is a single valid web URL, store as URL item.
  if (!trimmed.contains(QLatin1Char('\n'))
      && (trimmed.startsWith(QStringLiteral("http://")) || trimmed.startsWith(QStringLiteral("https://")))) {
    const QUrl url(trimmed);
    if (url.isValid()) {
      return addUrls({url}) > 0;
    }
  }

  const QByteArray utf8 = text.toUtf8();
  const QString hash = QString::fromLatin1(
    QCryptographicHash::hash(utf8, QCryptographicHash::Sha256).toHex()
  );

  QString preview = trimmed.simplified();
  if (preview.size() > 48) {
    preview = preview.left(45) + QStringLiteral("...");
  }

  ShelfItem item;
  item.name = preview;
  item.kind = QStringLiteral("text");
  item.rawText = text;
  item.mimeType = QStringLiteral("text/plain");
  item.iconName = QStringLiteral("text-plain");
  item.sizeBytes = utf8.size();
  item.dedupeKey = QStringLiteral("text:%1").arg(hash);

  return appendItem(std::move(item));
}

bool ShelfModel::updateTextAt(int index, const QString &newText) {
  if (index < 0 || index >= m_items.size()) {
    return false;
  }
  ShelfItem &item = m_items[index];
  if (item.kind != QStringLiteral("text")) {
    return false;
  }
  const QString trimmed = newText.trimmed();
  if (trimmed.isEmpty()) {
    return false;
  }

  const QByteArray utf8 = newText.toUtf8();
  const QString hash = QString::fromLatin1(
    QCryptographicHash::hash(utf8, QCryptographicHash::Sha256).toHex()
  );

  QString preview = trimmed.simplified();
  if (preview.size() > 48) {
    preview = preview.left(45) + QStringLiteral("...");
  }

  item.name = preview;
  item.rawText = newText;
  item.sizeBytes = utf8.size();
  item.dedupeKey = QStringLiteral("text:%1").arg(hash);

  if (!item.tempMaterializedPath.isEmpty()) {
    QFile::remove(item.tempMaterializedPath);
    item.tempMaterializedPath.clear();
  }

  const QModelIndex modelIdx = this->index(index, 0);
  Q_EMIT dataChanged(modelIdx, modelIdx);
  Q_EMIT totalSizeBytesChanged();
  return true;
}

QString ShelfModel::rawTextAt(int index) const {
  if (index < 0 || index >= m_items.size()) {
    return {};
  }
  return m_items.at(index).rawText;
}

QVariantMap ShelfModel::itemInfoAt(int index) const {
  if (index < 0 || index >= m_items.size()) {
    return {};
  }
  const ShelfItem &item = m_items.at(index);
  QVariantMap info;
  info.insert(QStringLiteral("name"), item.name);
  info.insert(QStringLiteral("kind"), item.kind);
  info.insert(QStringLiteral("iconName"), item.iconName);
  info.insert(QStringLiteral("hasThumbnail"), item.hasThumbnail);
  info.insert(QStringLiteral("thumbnailUrl"),
              item.hasThumbnail ? QStringLiteral("image://shelfthumb/%1").arg(item.id) : QString());
  info.insert(QStringLiteral("localPath"), item.localPath);
  info.insert(QStringLiteral("formattedSize"), formatByteSize(item.sizeBytes));
  return info;
}

bool ShelfModel::addImage(const QImage &image, const QString &suggestedName) {
  if (image.isNull()) {
    return false;
  }

  const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
  const QByteArray pixels(reinterpret_cast<const char *>(rgba.constBits()),
                          static_cast<qsizetype>(rgba.sizeInBytes()));
  const QString imgHash = QString::fromLatin1(
    QCryptographicHash::hash(pixels, QCryptographicHash::Sha256).toHex()
  );
  const QString dedupeKey = QStringLiteral("img:%1x%2:%3")
                              .arg(image.width())
                              .arg(image.height())
                              .arg(imgHash);
  if (containsKey(dedupeKey)) {
    return false;
  }

  const QString dir = ensureTempDir();
  const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
  const QString fileName = suggestedName.isEmpty()
                             ? QStringLiteral("image-%1.png").arg(stamp)
                             : suggestedName;
  const QString filePath = QDir(dir).filePath(fileName);

  if (!image.save(filePath, "PNG")) {
    return false;
  }

  QFileInfo info(filePath);
  ShelfItem item;
  item.name = info.fileName();
  item.kind = QStringLiteral("image");
  item.localPath = filePath;
  item.url = QUrl::fromLocalFile(filePath);
  item.mimeType = QStringLiteral("image/png");
  item.iconName = QStringLiteral("image-png");
  item.sizeBytes = info.size();
  item.hasThumbnail = true;
  item.isTempFile = true;
  item.dedupeKey = dedupeKey;

  return appendItem(std::move(item));
}

bool ShelfModel::replaceItemWithTempFile(int index, const QString &filePath) {
  if (index < 0 || index >= m_items.size()) {
    return false;
  }
  QFileInfo info(filePath);
  if (!info.exists()) {
    return false;
  }

  ShelfItem &item = m_items[index];
  if (item.isTempFile && !item.localPath.isEmpty() && item.localPath != filePath) {
    QFile::remove(item.localPath);
  }
  if (!item.tempMaterializedPath.isEmpty() && item.tempMaterializedPath != filePath) {
    QFile::remove(item.tempMaterializedPath);
    item.tempMaterializedPath.clear();
  }

  QMimeDatabase mimeDb;
  const QMimeType mime = mimeDb.mimeTypeForFile(info);
  item.id = QStringLiteral("item-%1").arg(s_globalNextId++);
  item.name = info.fileName();
  item.localPath = info.absoluteFilePath();
  item.url = QUrl::fromLocalFile(item.localPath);
  item.mimeType = mime.name();
  item.iconName = mime.iconName().isEmpty() ? QStringLiteral("application-octet-stream") : mime.iconName();
  item.sizeBytes = info.isDir() ? 0 : info.size();
  item.isTempFile = true;
  item.dedupeKey = QStringLiteral("file:%1").arg(item.localPath);

  if (info.isDir()) {
    item.kind = QStringLiteral("folder");
    item.iconName = QStringLiteral("folder");
    item.hasThumbnail = false;
  } else if (mime.name().startsWith(QStringLiteral("image/"))) {
    item.kind = QStringLiteral("image");
    item.hasThumbnail = true;
  } else if (isArchiveMime(mime.name(), info.suffix())) {
    item.kind = QStringLiteral("archive");
    item.hasThumbnail = false;
  } else {
    item.kind = QStringLiteral("file");
    item.hasThumbnail = false;
  }

  const QModelIndex modelIdx = this->index(index, 0);
  Q_EMIT dataChanged(modelIdx, modelIdx);
  Q_EMIT totalSizeBytesChanged();
  return true;
}

void ShelfModel::setUndoExpireMs(int ms) {
  m_undoExpireTimer.setInterval(qMax(1, ms));
}

void ShelfModel::discardUndoSnapshot() {
  m_undoExpireTimer.stop();
  if (m_undoSnapshot.isEmpty()) {
    return;
  }

  QSet<QString> livePaths;
  for (const ShelfItem &live : m_items) {
    if (!live.localPath.isEmpty()) {
      livePaths.insert(live.localPath);
    }
    if (!live.tempMaterializedPath.isEmpty()) {
      livePaths.insert(live.tempMaterializedPath);
    }
  }

  for (const ShelfItem &old : m_undoSnapshot) {
    if (old.isTempFile && !old.localPath.isEmpty() && !livePaths.contains(old.localPath)) {
      QFile::remove(old.localPath);
    }
    if (!old.tempMaterializedPath.isEmpty() && !livePaths.contains(old.tempMaterializedPath)) {
      QFile::remove(old.tempMaterializedPath);
    }
  }

  m_undoSnapshot.clear();
  Q_EMIT undoAvailableChanged();
}

void ShelfModel::captureUndoSnapshot() {
  if (m_items.isEmpty()) {
    return;
  }
  const bool hadUndo = !m_undoSnapshot.isEmpty();
  if (hadUndo) {
    // Discard any temp files from the previous snapshot that are not in m_items.
    QSet<QString> livePaths;
    for (const ShelfItem &live : m_items) {
      if (!live.localPath.isEmpty()) {
        livePaths.insert(live.localPath);
      }
      if (!live.tempMaterializedPath.isEmpty()) {
        livePaths.insert(live.tempMaterializedPath);
      }
    }
    for (const ShelfItem &old : m_undoSnapshot) {
      if (old.isTempFile && !old.localPath.isEmpty() && !livePaths.contains(old.localPath)) {
        QFile::remove(old.localPath);
      }
      if (!old.tempMaterializedPath.isEmpty() && !livePaths.contains(old.tempMaterializedPath)) {
        QFile::remove(old.tempMaterializedPath);
      }
    }
  }
  m_undoSnapshot = m_items;
  m_undoExpireTimer.start();
  if (!hadUndo) {
    Q_EMIT undoAvailableChanged();
  }
}

void ShelfModel::removeAtInternal(int index, bool captureUndo) {
  if (index < 0 || index >= m_items.size()) {
    return;
  }

  if (captureUndo) {
    captureUndoSnapshot();
  }

  beginRemoveRows(QModelIndex(), index, index);
  m_items.removeAt(index);
  endRemoveRows();

  if (!m_selectedIndices.isEmpty()) {
    QSet<int> shifted;
    for (int idx : m_selectedIndices) {
      if (idx < index) {
        shifted.insert(idx);
      } else if (idx > index) {
        shifted.insert(idx - 1);
      }
    }
    const bool changed = (shifted != m_selectedIndices);
    m_selectedIndices = shifted;
    if (m_selectionAnchor == index) {
      m_selectionAnchor = m_items.isEmpty() ? -1 : qMin(index, static_cast<int>(m_items.size()) - 1);
    } else if (m_selectionAnchor > index) {
      --m_selectionAnchor;
    }
    if (changed) {
      Q_EMIT selectionChanged();
    }
  }

  Q_EMIT countChanged();
  Q_EMIT totalSizeBytesChanged();
  if (captureUndo) {
    Q_EMIT itemsRemovedForUndo(1, false);
  }
}

void ShelfModel::removeAt(int index) {
  removeAtInternal(index, true);
}

void ShelfModel::clear() {
  if (m_items.isEmpty()) {
    return;
  }

  const int removedCount = m_items.size();
  captureUndoSnapshot();

  const bool hadSelection = !m_selectedIndices.isEmpty();
  beginResetModel();
  m_items.clear();
  m_selectedIndices.clear();
  m_selectionAnchor = -1;
  endResetModel();

  if (hadSelection) {
    Q_EMIT selectionChanged();
  }
  Q_EMIT countChanged();
  Q_EMIT totalSizeBytesChanged();
  Q_EMIT itemsRemovedForUndo(removedCount, true);
}

bool ShelfModel::undoLastRemoval() {
  if (m_undoSnapshot.isEmpty()) {
    return false;
  }

  QVector<ShelfItem> restored = m_undoSnapshot;
  // Preserve any newly added non-duplicate items dropped after the clear/remove.
  QSet<QString> restoredKeys;
  for (const ShelfItem &it : restored) {
    restoredKeys.insert(it.dedupeKey);
  }
  for (const ShelfItem &cur : m_items) {
    if (!restoredKeys.contains(cur.dedupeKey)) {
      restored.push_back(cur);
      restoredKeys.insert(cur.dedupeKey);
    }
  }

  const bool hadSelection = !m_selectedIndices.isEmpty();
  beginResetModel();
  m_items = std::move(restored);
  m_undoExpireTimer.stop();
  m_undoSnapshot.clear();
  m_selectedIndices.clear();
  m_selectionAnchor = -1;
  endResetModel();

  if (hadSelection) {
    Q_EMIT selectionChanged();
  }
  Q_EMIT undoAvailableChanged();
  Q_EMIT countChanged();
  Q_EMIT totalSizeBytesChanged();
  return true;
}

bool ShelfModel::isSelected(int index) const {
  return m_selectedIndices.contains(index);
}

void ShelfModel::selectSingle(int index) {
  if (index < 0 || index >= m_items.size()) {
    clearSelection();
    return;
  }
  if (m_selectedIndices.size() == 1 && m_selectedIndices.contains(index)) {
    m_selectionAnchor = index;
    return;
  }
  m_selectedIndices.clear();
  m_selectedIndices.insert(index);
  m_selectionAnchor = index;
  if (!m_items.isEmpty()) {
    Q_EMIT dataChanged(this->index(0, 0), this->index(m_items.size() - 1, 0), {SelectedRole});
  }
  Q_EMIT selectionChanged();
}

void ShelfModel::toggleSelect(int index) {
  if (index < 0 || index >= m_items.size()) {
    return;
  }
  if (m_selectedIndices.contains(index)) {
    m_selectedIndices.remove(index);
  } else {
    m_selectedIndices.insert(index);
  }
  m_selectionAnchor = index;
  const QModelIndex modelIdx = this->index(index, 0);
  Q_EMIT dataChanged(modelIdx, modelIdx, {SelectedRole});
  Q_EMIT selectionChanged();
}

void ShelfModel::selectRange(int index) {
  if (index < 0 || index >= m_items.size()) {
    return;
  }
  const int anchor = (m_selectionAnchor >= 0 && m_selectionAnchor < m_items.size())
                       ? m_selectionAnchor
                       : index;
  const int lo = qMin(anchor, index);
  const int hi = qMax(anchor, index);
  m_selectedIndices.clear();
  for (int i = lo; i <= hi; ++i) {
    m_selectedIndices.insert(i);
  }
  m_selectionAnchor = anchor;
  if (!m_items.isEmpty()) {
    Q_EMIT dataChanged(this->index(0, 0), this->index(m_items.size() - 1, 0), {SelectedRole});
  }
  Q_EMIT selectionChanged();
}

void ShelfModel::selectAll() {
  if (m_items.isEmpty()) {
    return;
  }
  if (m_selectedIndices.size() == m_items.size()) {
    return;
  }
  m_selectedIndices.clear();
  for (int i = 0; i < m_items.size(); ++i) {
    m_selectedIndices.insert(i);
  }
  m_selectionAnchor = 0;
  Q_EMIT dataChanged(this->index(0, 0), this->index(m_items.size() - 1, 0), {SelectedRole});
  Q_EMIT selectionChanged();
}

void ShelfModel::clearSelection() {
  if (m_selectedIndices.isEmpty()) {
    m_selectionAnchor = -1;
    return;
  }
  m_selectedIndices.clear();
  m_selectionAnchor = -1;
  if (!m_items.isEmpty()) {
    Q_EMIT dataChanged(this->index(0, 0), this->index(m_items.size() - 1, 0), {SelectedRole});
  }
  Q_EMIT selectionChanged();
}

void ShelfModel::removeSelected() {
  const QVector<int> sorted = selectedIndices();
  if (sorted.isEmpty()) {
    return;
  }
  captureUndoSnapshot();
  for (int i = sorted.size() - 1; i >= 0; --i) {
    removeAtInternal(sorted.at(i), false);
  }
  Q_EMIT itemsRemovedForUndo(sorted.size(), false);
}

QVector<int> ShelfModel::selectedIndices() const {
  QVector<int> sorted;
  sorted.reserve(m_selectedIndices.size());
  for (int idx : m_selectedIndices) {
    if (idx >= 0 && idx < m_items.size()) {
      sorted.push_back(idx);
    }
  }
  std::sort(sorted.begin(), sorted.end());
  return sorted;
}

QVector<int> ShelfModel::effectiveTargetIndices() const {
  if (!m_selectedIndices.isEmpty()) {
    return selectedIndices();
  }
  QVector<int> all;
  all.reserve(m_items.size());
  for (int i = 0; i < m_items.size(); ++i) {
    all.push_back(i);
  }
  return all;
}

QString ShelfModel::materializeItem(ShelfItem &item) {
  if (!item.localPath.isEmpty() && QFileInfo::exists(item.localPath)) {
    return item.localPath;
  }
  if (!item.tempMaterializedPath.isEmpty() && QFileInfo::exists(item.tempMaterializedPath)) {
    return item.tempMaterializedPath;
  }

  const QString dir = ensureTempDir();
  const QString shortId = QUuid::createUuid().toString(QUuid::Id128).left(8);

  if (item.kind == QStringLiteral("url") && item.url.isValid()) {
    const QString path = QDir(dir).filePath(QStringLiteral("link-%1.desktop").arg(shortId));
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      const QString content = QStringLiteral(
        "[Desktop Entry]\nType=Link\nName=%1\nURL=%2\n"
      ).arg(item.name, item.url.toString());
      file.write(content.toUtf8());
      file.close();
      item.tempMaterializedPath = path;
      return path;
    }
  } else if (!item.rawText.isEmpty()) {
    const QString path = QDir(dir).filePath(QStringLiteral("snippet-%1.txt").arg(shortId));
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      file.write(item.rawText.toUtf8());
      file.close();
      item.tempMaterializedPath = path;
      return path;
    }
  }

  return {};
}

QStringList ShelfModel::materializeEffectiveToLocalPaths() {
  const QVector<int> indices = effectiveTargetIndices();
  QStringList paths;
  paths.reserve(indices.size());
  for (int idx : indices) {
    const QString path = materializeItem(m_items[idx]);
    if (!path.isEmpty()) {
      paths.push_back(path);
    }
  }
  return paths;
}

QMimeData *ShelfModel::buildMimeDataForIndices(const QVector<int> &indices) const {
  auto *mime = new QMimeData();
  QList<QUrl> urls;
  QStringList textLines;

  for (int idx : indices) {
    if (idx < 0 || idx >= m_items.size()) {
      continue;
    }
    const ShelfItem &item = m_items.at(idx);
    if (!item.localPath.isEmpty()) {
      urls.push_back(QUrl::fromLocalFile(item.localPath));
      textLines.push_back(item.localPath);
    } else if (item.url.isValid()) {
      urls.push_back(item.url);
      textLines.push_back(item.url.toString());
    } else if (!item.rawText.isEmpty()) {
      textLines.push_back(item.rawText);
    }
  }

  if (!urls.isEmpty()) {
    mime->setUrls(urls);
  }
  if (!textLines.isEmpty()) {
    mime->setText(textLines.join(QLatin1Char('\n')));
  }
  return mime;
}

QMimeData *ShelfModel::buildMimeDataForAll() const {
  QVector<int> all;
  all.reserve(m_items.size());
  for (int i = 0; i < m_items.size(); ++i) {
    all.push_back(i);
  }
  return buildMimeDataForIndices(all);
}

QMimeData *ShelfModel::buildMimeDataForIndex(int index) const {
  if (index < 0 || index >= m_items.size()) {
    return nullptr;
  }

  const ShelfItem &item = m_items.at(index);
  auto *mime = new QMimeData();

  if (!item.localPath.isEmpty()) {
    mime->setUrls({QUrl::fromLocalFile(item.localPath)});
    mime->setText(item.localPath);
  } else if (item.url.isValid()) {
    mime->setUrls({item.url});
    mime->setText(item.url.toString());
  } else if (!item.rawText.isEmpty()) {
    mime->setText(item.rawText);
  }
  return mime;
}

Qt::DropAction ShelfModel::resolveDefaultDropAction(bool preferMove, bool shiftHeld) {
  return (preferMove != shiftHeld) ? Qt::MoveAction : Qt::CopyAction;
}

void ShelfModel::handleDragCompleted(Qt::DropAction result, int singleIndex, bool autoClear) {
  if (result == Qt::IgnoreAction) {
    return;
  }
  if (autoClear || result == Qt::MoveAction) {
    if (singleIndex >= 0) {
      removeAt(singleIndex);
    } else if (singleIndex == -2) {
      removeSelected();
    } else {
      clear();
    }
  }
}

void ShelfModel::executeDrag(QMimeData *mimeData,
                             const QString &labelText,
                             Qt::DropAction defaultAction,
                             int singleIndex) {
  if (!mimeData || m_isDraggingOut) {
    delete mimeData;
    return;
  }

  m_isDraggingOut = true;
  Q_EMIT isDraggingOutChanged();
  Q_EMIT dragStarted();

  auto *drag = new QDrag(this);
  drag->setMimeData(mimeData);
  const QString badge = (defaultAction == Qt::MoveAction)
                          ? QStringLiteral("Move: %1").arg(labelText)
                          : labelText;
  drag->setPixmap(makeDragBadgePixmap(badge));
  drag->setHotSpot(QPoint(20, 22));

  const Qt::DropAction result = drag->exec(Qt::CopyAction | Qt::MoveAction, defaultAction);

  m_isDraggingOut = false;
  Q_EMIT isDraggingOutChanged();
  Q_EMIT dragFinished(result != Qt::IgnoreAction, result == Qt::MoveAction, singleIndex);
}

void ShelfModel::startDragAll(bool preferMove) {
  if (m_items.isEmpty()) {
    return;
  }
  const bool shiftHeld = QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
  const Qt::DropAction defaultAction = resolveDefaultDropAction(preferMove, shiftHeld);
  const QString label = m_items.size() == 1
                          ? m_items.first().name
                          : QStringLiteral("%1 items").arg(m_items.size());
  executeDrag(buildMimeDataForAll(), label, defaultAction, -1);
}

void ShelfModel::startDragSingle(int index, bool preferMove) {
  if (index < 0 || index >= m_items.size()) {
    return;
  }
  const bool shiftHeld = QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
  const Qt::DropAction defaultAction = resolveDefaultDropAction(preferMove, shiftHeld);
  executeDrag(buildMimeDataForIndex(index), m_items.at(index).name, defaultAction, index);
}

void ShelfModel::startDragSelected(bool preferMove) {
  const QVector<int> sel = selectedIndices();
  if (sel.isEmpty()) {
    startDragAll(preferMove);
    return;
  }
  if (sel.size() == 1) {
    startDragSingle(sel.first(), preferMove);
    return;
  }
  const bool shiftHeld = QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
  const Qt::DropAction defaultAction = resolveDefaultDropAction(preferMove, shiftHeld);
  const QString label = QStringLiteral("%1 selected items").arg(sel.size());
  executeDrag(buildMimeDataForIndices(sel), label, defaultAction, -2);
}

QJsonArray ShelfModel::toJson(const QString &blobDir) const {
  QJsonArray arr;
  for (const ShelfItem &item : m_items) {
    QJsonObject obj;
    if (!item.localPath.isEmpty() && QFileInfo::exists(item.localPath)) {
      if (item.isTempFile && !blobDir.isEmpty()) {
        QDir dir(blobDir);
        if (!dir.exists()) {
          dir.mkpath(QStringLiteral("."));
        }
        const QString shortId = QUuid::createUuid().toString(QUuid::Id128).left(8);
        const QString blobName = QStringLiteral("%1-%2").arg(shortId, item.name);
        const QString destPath = dir.filePath(blobName);
        if (QFile::copy(item.localPath, destPath)) {
          obj.insert(QStringLiteral("type"), QStringLiteral("blob"));
          obj.insert(QStringLiteral("blobName"), blobName);
          obj.insert(QStringLiteral("fileName"), item.name);
          arr.append(obj);
        }
      } else {
        obj.insert(QStringLiteral("type"), QStringLiteral("file"));
        obj.insert(QStringLiteral("path"), item.localPath);
        arr.append(obj);
      }
    } else if (item.kind == QStringLiteral("url") && item.url.isValid()) {
      obj.insert(QStringLiteral("type"), QStringLiteral("url"));
      obj.insert(QStringLiteral("url"), item.url.toString());
      arr.append(obj);
    } else if (item.kind == QStringLiteral("text") && !item.rawText.isEmpty()) {
      obj.insert(QStringLiteral("type"), QStringLiteral("text"));
      obj.insert(QStringLiteral("text"), item.rawText);
      arr.append(obj);
    }
  }
  return arr;
}

int ShelfModel::loadFromJson(const QJsonArray &items, const QString &blobDir) {
  int loaded = 0;
  for (const QJsonValue &val : items) {
    const QJsonObject obj = val.toObject();
    const QString type = obj.value(QStringLiteral("type")).toString();
    if (type == QStringLiteral("file")) {
      const QString path = obj.value(QStringLiteral("path")).toString();
      if (!path.isEmpty() && QFileInfo::exists(path)) {
        loaded += addUrls({QUrl::fromLocalFile(path)});
      }
    } else if (type == QStringLiteral("blob")) {
      const QString blobName = obj.value(QStringLiteral("blobName")).toString();
      const QString fileName = obj.value(QStringLiteral("fileName")).toString();
      const QString srcBlob = QDir(blobDir).filePath(blobName);
      if (!blobName.isEmpty() && QFileInfo::exists(srcBlob)) {
        const QString dir = ensureTempDir();
        QString destPath = QDir(dir).filePath(fileName.isEmpty() ? blobName : fileName);
        int suffix = 1;
        while (QFileInfo::exists(destPath)) {
          const QFileInfo fi(fileName.isEmpty() ? blobName : fileName);
          destPath = QDir(dir).filePath(
            fi.suffix().isEmpty()
              ? QStringLiteral("%1-%2").arg(fi.completeBaseName()).arg(suffix++)
              : QStringLiteral("%1-%2.%3").arg(fi.completeBaseName()).arg(suffix++).arg(fi.suffix())
          );
        }
        if (QFile::copy(srcBlob, destPath)) {
          const int prevCount = m_items.size();
          if (addUrls({QUrl::fromLocalFile(destPath)}) > 0 && m_items.size() > prevCount) {
            m_items.last().isTempFile = true;
            ++loaded;
          }
        }
      }
    } else if (type == QStringLiteral("url")) {
      const QUrl url(obj.value(QStringLiteral("url")).toString());
      if (url.isValid()) {
        loaded += addUrls({url});
      }
    } else if (type == QStringLiteral("text")) {
      if (addText(obj.value(QStringLiteral("text")).toString())) {
        ++loaded;
      }
    }
  }
  return loaded;
}

QString ShelfModel::formatByteSize(qint64 bytes) {
  if (bytes <= 0) {
    return QStringLiteral("0 B");
  }
  constexpr double kUnit = 1024.0;
  if (bytes < 1024) {
    return QStringLiteral("%1 B").arg(bytes);
  }
  if (bytes < 1024 * 1024) {
    return QStringLiteral("%1 KiB").arg(QString::number(bytes / kUnit, 'f', 1));
  }
  if (bytes < 1024LL * 1024LL * 1024LL) {
    return QStringLiteral("%1 MiB").arg(QString::number(bytes / (kUnit * kUnit), 'f', 1));
  }
  return QStringLiteral("%1 GiB").arg(QString::number(bytes / (kUnit * kUnit * kUnit), 'f', 2));
}
