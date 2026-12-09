#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>

class AppSettings;
class ShelfModel;
struct ShelfItem;

class ActionEngine : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
  Q_PROPERTY(bool webpSupported READ webpSupported CONSTANT)
  Q_PROPERTY(QVariantList kdeConnectDevices READ kdeConnectDevices NOTIFY kdeConnectDevicesChanged)

public:
  explicit ActionEngine(ShelfModel *model, AppSettings *settings, QObject *parent = nullptr);

  bool busy() const { return m_busy; }
  bool webpSupported() const;
  QVariantList kdeConnectDevices() const { return m_kdeConnectDevices; }

  Q_INVOKABLE void createArchive(const QString &formatOverride = QString());
  Q_INVOKABLE void copyPaths();
  Q_INVOKABLE int pasteClipboard();
  Q_INVOKABLE void refreshKdeConnectDevices();
  Q_INVOKABLE void shareViaKdeConnect(const QString &deviceId = QString());
  Q_INVOKABLE void openItem(int index);
  Q_INVOKABLE QString saveTextItemAsFile(int index,
                                         const QString &extension = QStringLiteral("txt"),
                                         const QString &textOverride = QString());
  Q_INVOKABLE int processImages(const QString &operation, int targetIndex = -1);

  static QString formatPaths(const QVector<ShelfItem> &items, const QString &format);
  static QString shellQuote(const QString &path);

Q_SIGNALS:
  void busyChanged();
  void kdeConnectDevicesChanged();
  void toastMessage(const QString &message, bool isError);
  void archiveCreated(const QUrl &archiveUrl);

private:
  void setBusy(bool value);
  QString resolveOutputDir() const;

  ShelfModel *m_model = nullptr;
  AppSettings *m_settings = nullptr;
  bool m_busy = false;
  QVariantList m_kdeConnectDevices;
};
