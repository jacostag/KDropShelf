#include "ThumbnailImageProvider.h"

#include "ShelfModel.h"

#include <QImageReader>

ThumbnailImageProvider::ThumbnailImageProvider(ShelfModel *model)
  : QQuickImageProvider(QQuickImageProvider::Image)
{
  if (model) {
    m_models.push_back(model);
  }
}

void ThumbnailImageProvider::addModel(ShelfModel *model) {
  if (!model) {
    return;
  }
  for (const auto &existing : m_models) {
    if (existing == model) {
      return;
    }
  }
  m_models.push_back(model);
}

void ThumbnailImageProvider::removeModel(ShelfModel *model) {
  if (!model) {
    return;
  }
  m_models.erase(
    std::remove_if(m_models.begin(), m_models.end(), [model](const QPointer<ShelfModel> &ptr) {
      return ptr.isNull() || ptr.data() == model;
    }),
    m_models.end()
  );
}

QImage ThumbnailImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
  QString path;
  for (const auto &model : m_models) {
    if (!model) {
      continue;
    }
    path = model->localPathForId(id);
    if (!path.isEmpty()) {
      break;
    }
  }

  if (path.isEmpty()) {
    return {};
  }

  QImageReader reader(path);
  reader.setAutoTransform(true);

  const QSize targetSize = requestedSize.isValid() ? requestedSize : QSize(128, 128);
  const QSize origSize = reader.size();
  if (origSize.isValid()) {
    reader.setScaledSize(origSize.scaled(targetSize, Qt::KeepAspectRatio));
  }

  QImage img = reader.read();
  if (size) {
    *size = img.size();
  }
  return img;
}
