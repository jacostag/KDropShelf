#include "ThumbnailImageProvider.h"

#include "ShelfModel.h"

#include <QImageReader>

ThumbnailImageProvider::ThumbnailImageProvider(ShelfModel *model)
  : QQuickImageProvider(QQuickImageProvider::Image)
  , m_model(model)
{
}

QImage ThumbnailImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
  if (!m_model) {
    return {};
  }

  const QString path = m_model->localPathForId(id);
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
