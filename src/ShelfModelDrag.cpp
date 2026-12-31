#include "ShelfModel.h"

#include <QDir>
#include <QDrag>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPainter>
#include <QPixmap>

namespace {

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
