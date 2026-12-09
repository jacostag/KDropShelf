#pragma once

#include <QQuickImageProvider>

class ShelfModel;

class ThumbnailImageProvider : public QQuickImageProvider {
public:
  explicit ThumbnailImageProvider(ShelfModel *model);

  QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
  ShelfModel *m_model = nullptr;
};
