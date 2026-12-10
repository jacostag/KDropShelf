#pragma once

#include <QAbstractListModel>
#include <QImage>
#include <QJsonArray>
#include <QMimeData>
#include <QSet>
#include <QUrl>
#include <QVector>

struct ShelfItem {
  QString id;
  QString name;
  QString kind; // "file", "folder", "image", "url", "text", "archive"
  QString localPath;
  QString tempMaterializedPath;
  QString rawText;
  QUrl url;
  QString mimeType;
  QString iconName;
  qint64 sizeBytes = 0;
  bool hasThumbnail = false;
  bool isTempFile = false;
  QString dedupeKey;
};

class ShelfModel : public QAbstractListModel {
  Q_OBJECT
  Q_PROPERTY(int count READ count NOTIFY countChanged)
  Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
  Q_PROPERTY(bool canUndo READ canUndo NOTIFY undoAvailableChanged)
  Q_PROPERTY(bool hasImages READ hasImages NOTIFY countChanged)
  Q_PROPERTY(qint64 totalSizeBytes READ totalSizeBytes NOTIFY totalSizeBytesChanged)
  Q_PROPERTY(QString formattedTotalSize READ formattedTotalSize NOTIFY totalSizeBytesChanged)
  Q_PROPERTY(bool isDraggingOut READ isDraggingOut NOTIFY isDraggingOutChanged)

public:
  enum Roles {
    IdRole = Qt::UserRole + 1,
    NameRole,
    KindRole,
    LocalPathRole,
    RawTextRole,
    UrlRole,
    MimeTypeRole,
    IconNameRole,
    SizeBytesRole,
    FormattedSizeRole,
    HasThumbnailRole,
    ThumbnailUrlRole,
    SelectedRole,
  };

  explicit ShelfModel(const QString &tempBaseDir = QString(), QObject *parent = nullptr);
  ~ShelfModel() override;

  int rowCount(const QModelIndex &parent = QModelIndex()) const override;
  QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
  QHash<int, QByteArray> roleNames() const override;

  int count() const { return m_items.size(); }
  int selectedCount() const { return m_selectedIndices.size(); }
  bool canUndo() const { return !m_undoSnapshot.isEmpty(); }
  bool hasImages() const;
  qint64 totalSizeBytes() const;
  QString formattedTotalSize() const;
  bool isDraggingOut() const { return m_isDraggingOut; }
  QString tempDirPath() const { return m_tempDirPath; }
  QString ensureTempDirPath();

  const QVector<ShelfItem> &items() const { return m_items; }
  QString localPathForId(const QString &id) const;

  Q_INVOKABLE int addUrls(const QList<QUrl> &urls);
  Q_INVOKABLE int addUriStrings(const QStringList &uris);
  Q_INVOKABLE bool addText(const QString &text);
  Q_INVOKABLE bool updateTextAt(int index, const QString &newText);
  Q_INVOKABLE QString rawTextAt(int index) const;
  Q_INVOKABLE bool addImage(const QImage &image, const QString &suggestedName = QString());
  bool replaceItemWithTempFile(int index, const QString &filePath);
  Q_INVOKABLE void removeAt(int index);
  Q_INVOKABLE void clear();
  Q_INVOKABLE bool undoLastRemoval();

  Q_INVOKABLE bool isSelected(int index) const;
  Q_INVOKABLE void selectSingle(int index);
  Q_INVOKABLE void toggleSelect(int index);
  Q_INVOKABLE void selectRange(int index);
  Q_INVOKABLE void selectAll();
  Q_INVOKABLE void clearSelection();
  Q_INVOKABLE void removeSelected();

  Q_INVOKABLE void startDragAll(bool preferMove = false);
  Q_INVOKABLE void startDragSingle(int index, bool preferMove = false);
  Q_INVOKABLE void startDragSelected(bool preferMove = false);

  QVector<int> selectedIndices() const;
  QVector<int> effectiveTargetIndices() const;
  QStringList materializeAllToLocalPaths();
  QStringList materializeEffectiveToLocalPaths();
  QMimeData *buildMimeDataForIndices(const QVector<int> &indices) const;
  QMimeData *buildMimeDataForAll() const;
  QMimeData *buildMimeDataForIndex(int index) const;
  void handleDragCompleted(Qt::DropAction result, int singleIndex, bool autoClear);
  QJsonArray toJson(const QString &blobDir) const;
  int loadFromJson(const QJsonArray &items, const QString &blobDir);

  static Qt::DropAction resolveDefaultDropAction(bool preferMove, bool shiftHeld);
  static QString formatByteSize(qint64 bytes);

Q_SIGNALS:
  void countChanged();
  void selectionChanged();
  void undoAvailableChanged();
  void itemsRemovedForUndo(int removedCount, bool wasClear);
  void totalSizeBytesChanged();
  void isDraggingOutChanged();
  void dragStarted();
  void dragFinished(bool accepted, bool wasMove, int singleIndex);

private:
  bool containsKey(const QString &dedupeKey) const;
  bool appendItem(ShelfItem item);
  void removeAtInternal(int index, bool captureUndo);
  void captureUndoSnapshot();
  void discardUndoSnapshot();
  QString ensureTempDir();
  QString materializeItem(ShelfItem &item);
  void executeDrag(QMimeData *mimeData, const QString &labelText, Qt::DropAction defaultAction, int singleIndex);

  QVector<ShelfItem> m_items;
  QVector<ShelfItem> m_undoSnapshot;
  QSet<int> m_selectedIndices;
  int m_selectionAnchor = -1;
  QString m_tempDirPath;
  bool m_isDraggingOut = false;
  static int s_globalNextId;
};
