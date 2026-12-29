#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class AppSettings;
class LanShareServer;
class ShelfModel;
struct ShelfItem;

class ActionEngine : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
  Q_PROPERTY(bool webpSupported READ webpSupported CONSTANT)
  Q_PROPERTY(bool lanShareActive READ lanShareActive NOTIFY lanShareChanged)
  Q_PROPERTY(QString lanShareUrl READ lanShareUrl NOTIFY lanShareChanged)
  Q_PROPERTY(QString lanShareQrDataUrl READ lanShareQrDataUrl NOTIFY lanShareChanged)
  Q_PROPERTY(QVariantList kdeConnectDevices READ kdeConnectDevices NOTIFY kdeConnectDevicesChanged)

public:
  explicit ActionEngine(ShelfModel *model, AppSettings *settings, QObject *parent = nullptr);
  ~ActionEngine() override;

  bool busy() const { return m_busy; }
  bool webpSupported() const;
  bool lanShareActive() const;
  QString lanShareUrl() const;
  QString lanShareQrDataUrl() const { return m_lanShareQrDataUrl; }
  quint16 lanSharePort() const;
  QString lanShareToken() const;
  QVariantList kdeConnectDevices() const { return m_kdeConnectDevices; }

  Q_INVOKABLE void createArchive(const QString &formatOverride = QString());
  Q_INVOKABLE void copyPaths();
  Q_INVOKABLE void copyItem(int index);
  Q_INVOKABLE int pasteClipboard(bool silent = false);
  int stageClipboardFromWatch();
  void syncObservedClipboardKey();
  bool isRecentInternalClipboardWrite() const;
  Q_INVOKABLE void refreshKdeConnectDevices();
  Q_INVOKABLE void shareViaKdeConnect(const QString &deviceId = QString());
  Q_INVOKABLE void openItem(int index);
  Q_INVOKABLE bool canShowInFolder(int index) const;
  Q_INVOKABLE void showInFolder(int index);
  Q_INVOKABLE void pickAndAddFiles();
  Q_INVOKABLE QString saveTextItemAsFile(int index,
                                         const QString &extension = QStringLiteral("txt"),
                                         const QString &textOverride = QString());
  Q_INVOKABLE int processImages(const QString &operation, int targetIndex = -1);
  Q_INVOKABLE QString combineImagesToPdf(int targetIndex = -1);
  Q_INVOKABLE QString previewBatchRename(const QString &prefix,
                                         const QString &suffix,
                                         bool sequential,
                                         bool normalize) const;
  Q_INVOKABLE int batchRename(const QString &prefix,
                              const QString &suffix,
                              bool sequential,
                              bool normalize);
  Q_INVOKABLE bool startLanShare();
  Q_INVOKABLE void stopLanShare();
  Q_INVOKABLE void copyLanShareUrl();
  Q_INVOKABLE void runCustomActionById(const QString &actionId);
  Q_INVOKABLE bool customActionMatchesShelf(const QString &actionId) const;
  Q_INVOKABLE QVariantMap testCustomAction(const QString &matchRegex,
                                           const QString &command,
                                           const QString &samplePath) const;
  Q_INVOKABLE QVariantMap buildPreview(int index);

  static QString formatPaths(const QVector<ShelfItem> &items, const QString &format);
  static QString shellQuote(const QString &path);
  static QString expandCommandTemplate(const QString &cmdTemplate, const QStringList &quotedPaths);
  static QString computeRenamedFileName(const QString &originalFileName,
                                        const QString &prefix,
                                        const QString &suffix,
                                        bool sequential,
                                        int seqIndex,
                                        int seqWidth,
                                        bool normalize);

Q_SIGNALS:
  void busyChanged();
  void lanShareChanged();
  void kdeConnectDevicesChanged();
  void toastMessage(const QString &message, bool isError);
  void archiveCreated(const QUrl &archiveUrl);
  void customActionFinished(bool ok, const QString &output);

private:
  void setBusy(bool value);
  void writeClipboardText(const QString &text);
  QString resolveOutputDir() const;
  void executeCustomCommand(const QString &actionLabel,
                            const QString &cmdTemplate,
                            const QString &outputBehavior = QStringLiteral("auto"));

  ShelfModel *m_model = nullptr;
  AppSettings *m_settings = nullptr;
  LanShareServer *m_lanServer = nullptr;
  QString m_lanShareQrDataUrl;
  QString m_suppressedClipboardKey;
  qint64 m_lastInternalClipboardWriteMs = 0;
  bool m_busy = false;
  bool m_kdeConnectRefreshInFlight = false;
  bool m_pendingAutoShare = false;
  QVariantList m_kdeConnectDevices;
};
