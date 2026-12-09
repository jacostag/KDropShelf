#pragma once

#include <QPointer>
#include <QQuickImageProvider>
#include <QVector>

class ShelfModel;

class ThumbnailImageProvider : public QQuickImageProvider {
public:
  explicit ThumbnailImageProvider(ShelfModel *model = nullptr);

  void addModel(ShelfModel *model);
  void removeModel(ShelfModel *model);

  QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
  QVector<QPointer<ShelfModel>> m_models;
};
