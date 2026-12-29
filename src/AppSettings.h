#pragma once

#include <KSharedConfig>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class QFileSystemWatcher;

class AppSettings : public QObject {
  Q_OBJECT

  // General
  Q_PROPERTY(bool autostart READ autostart WRITE setAutostart NOTIFY autostartChanged)
  Q_PROPERTY(bool onboardingDismissed READ onboardingDismissed WRITE setOnboardingDismissed NOTIFY onboardingDismissedChanged)
  Q_PROPERTY(bool enableIpc READ enableIpc WRITE setEnableIpc NOTIFY enableIpcChanged)

  // Trigger 1: KGlobalAccel
  Q_PROPERTY(bool enableGlobalShortcut READ enableGlobalShortcut WRITE setEnableGlobalShortcut NOTIFY enableGlobalShortcutChanged)
  Q_PROPERTY(bool autoSummonOnClipboard READ autoSummonOnClipboard WRITE setAutoSummonOnClipboard NOTIFY autoSummonOnClipboardChanged)

  // Trigger 2: KWin Cursor Shake
  Q_PROPERTY(bool enableCursorShake READ enableCursorShake WRITE setEnableCursorShake NOTIFY enableCursorShakeChanged)
  Q_PROPERTY(int shakeReversals READ shakeReversals WRITE setShakeReversals NOTIFY shakeReversalsChanged)
  Q_PROPERTY(int shakeWindowMs READ shakeWindowMs WRITE setShakeWindowMs NOTIFY shakeWindowMsChanged)
  Q_PROPERTY(int shakeMinDistancePx READ shakeMinDistancePx WRITE setShakeMinDistancePx NOTIFY shakeMinDistancePxChanged)

  // Trigger 3: LayerShellQt Screen Edge Strip
  Q_PROPERTY(bool enableEdgeZone READ enableEdgeZone WRITE setEnableEdgeZone NOTIFY enableEdgeZoneChanged)
  Q_PROPERTY(QString edgeAnchor READ edgeAnchor WRITE setEdgeAnchor NOTIFY edgeAnchorChanged)
  Q_PROPERTY(int edgeStripWidthPx READ edgeStripWidthPx WRITE setEdgeStripWidthPx NOTIFY edgeStripWidthPxChanged)
  Q_PROPERTY(int edgeHoverDwellMs READ edgeHoverDwellMs WRITE setEdgeHoverDwellMs NOTIFY edgeHoverDwellMsChanged)

  // Shelf Behavior
  Q_PROPERTY(bool spawnNearCursor READ spawnNearCursor WRITE setSpawnNearCursor NOTIFY spawnNearCursorChanged)
  Q_PROPERTY(QString defaultDragAction READ defaultDragAction WRITE setDefaultDragAction NOTIFY defaultDragActionChanged)
  Q_PROPERTY(bool autoClearAfterDragOut READ autoClearAfterDragOut WRITE setAutoClearAfterDragOut NOTIFY autoClearAfterDragOutChanged)
  Q_PROPERTY(bool autoHideAfterDragOut READ autoHideAfterDragOut WRITE setAutoHideAfterDragOut NOTIFY autoHideAfterDragOutChanged)
  Q_PROPERTY(bool persistSession READ persistSession WRITE setPersistSession NOTIFY persistSessionChanged)
  Q_PROPERTY(bool enableBlur READ enableBlur WRITE setEnableBlur NOTIFY enableBlurChanged)
  Q_PROPERTY(bool pinned READ pinned WRITE setPinned NOTIFY pinnedChanged)

  // Actions
  Q_PROPERTY(QString defaultArchiveFormat READ defaultArchiveFormat WRITE setDefaultArchiveFormat NOTIFY defaultArchiveFormatChanged)
  Q_PROPERTY(QString archiveOutputDir READ archiveOutputDir WRITE setArchiveOutputDir NOTIFY archiveOutputDirChanged)
  Q_PROPERTY(int zstdCompressionLevel READ zstdCompressionLevel WRITE setZstdCompressionLevel NOTIFY zstdCompressionLevelChanged)
  Q_PROPERTY(QString pathCopyFormat READ pathCopyFormat WRITE setPathCopyFormat NOTIFY pathCopyFormatChanged)
  Q_PROPERTY(QString kdeConnectMode READ kdeConnectMode WRITE setKdeConnectMode NOTIFY kdeConnectModeChanged)
  Q_PROPERTY(QVariantList customActions READ customActions NOTIFY customActionsChanged)
  Q_PROPERTY(QVariantList enabledCustomActions READ enabledCustomActions NOTIFY customActionsChanged)
  Q_PROPERTY(bool hasEnabledCustomActions READ hasEnabledCustomActions NOTIFY customActionsChanged)
  Q_PROPERTY(QString customActionsDir READ customActionsDir CONSTANT)

public:
  explicit AppSettings(const QString &configName = QStringLiteral("kdropshelfrc"),
                       bool syncKWinOnSave = true,
                       QObject *parent = nullptr);

  bool autostart() const { return m_autostart; }
  void setAutostart(bool value);
  bool onboardingDismissed() const { return m_onboardingDismissed; }
  void setOnboardingDismissed(bool value);
  bool enableIpc() const { return m_enableIpc; }
  void setEnableIpc(bool value);
  Q_INVOKABLE void refreshAutostartState();
  void setAutostartOverrideForTesting(const QString &autostartDir, bool forceXdgFallback = true);

  bool enableGlobalShortcut() const { return m_enableGlobalShortcut; }
  void setEnableGlobalShortcut(bool value);

  bool autoSummonOnClipboard() const { return m_autoSummonOnClipboard; }
  void setAutoSummonOnClipboard(bool value);

  bool enableCursorShake() const { return m_enableCursorShake; }
  void setEnableCursorShake(bool value);

  int shakeReversals() const { return m_shakeReversals; }
  void setShakeReversals(int value);

  int shakeWindowMs() const { return m_shakeWindowMs; }
  void setShakeWindowMs(int value);

  int shakeMinDistancePx() const { return m_shakeMinDistancePx; }
  void setShakeMinDistancePx(int value);

  bool enableEdgeZone() const { return m_enableEdgeZone; }
  void setEnableEdgeZone(bool value);

  QString edgeAnchor() const { return m_edgeAnchor; }
  void setEdgeAnchor(const QString &value);

  int edgeStripWidthPx() const { return m_edgeStripWidthPx; }
  void setEdgeStripWidthPx(int value);

  int edgeHoverDwellMs() const { return m_edgeHoverDwellMs; }
  void setEdgeHoverDwellMs(int value);

  bool spawnNearCursor() const { return m_spawnNearCursor; }
  void setSpawnNearCursor(bool value);

  QString defaultDragAction() const { return m_defaultDragAction; }
  void setDefaultDragAction(const QString &value);

  bool autoClearAfterDragOut() const { return m_autoClearAfterDragOut; }
  void setAutoClearAfterDragOut(bool value);

  bool autoHideAfterDragOut() const { return m_autoHideAfterDragOut; }
  void setAutoHideAfterDragOut(bool value);

  bool persistSession() const { return m_persistSession; }
  void setPersistSession(bool value);

  bool enableBlur() const { return m_enableBlur; }
  void setEnableBlur(bool value);

  bool pinned() const { return m_pinned; }
  void setPinned(bool value);

  QString defaultArchiveFormat() const { return m_defaultArchiveFormat; }
  void setDefaultArchiveFormat(const QString &value);

  QString archiveOutputDir() const { return m_archiveOutputDir; }
  void setArchiveOutputDir(const QString &value);

  int zstdCompressionLevel() const { return m_zstdCompressionLevel; }
  void setZstdCompressionLevel(int value);

  QString pathCopyFormat() const { return m_pathCopyFormat; }
  void setPathCopyFormat(const QString &value);

  QString kdeConnectMode() const { return m_kdeConnectMode; }
  void setKdeConnectMode(const QString &value);

  QVariantList customActions() const { return m_customActions; }
  QVariantList enabledCustomActions() const;
  bool hasEnabledCustomActions() const;
  QString customActionsDir() const { return m_customActionsDir; }
  Q_INVOKABLE void openCustomActionsDir() const;
  Q_INVOKABLE QVariantMap customActionById(const QString &id) const;
  Q_INVOKABLE void addCustomAction(const QString &name = QString(),
                                   const QString &command = QString(),
                                   bool enabled = true,
                                   const QString &iconKey = QStringLiteral("utilities-terminal"),
                                   const QString &matchRegex = QString(),
                                   const QString &outputBehavior = QStringLiteral("auto"));
  Q_INVOKABLE void updateCustomAction(int index,
                                      const QString &name,
                                      const QString &command,
                                      bool enabled,
                                      const QString &iconKey = QString(),
                                      const QString &matchRegex = QString(),
                                      const QString &outputBehavior = QString(),
                                      bool updateMetadata = false);
  Q_INVOKABLE void setCustomActionEnabled(int index, bool enabled);
  Q_INVOKABLE void removeCustomAction(int index);

  Q_INVOKABLE void resetDefaults();
  Q_INVOKABLE void reload();
  Q_INVOKABLE void openGlobalShortcutsKcm();

Q_SIGNALS:
  void autostartChanged();
  void onboardingDismissedChanged();
  void enableIpcChanged();
  void enableGlobalShortcutChanged();
  void autoSummonOnClipboardChanged();
  void enableCursorShakeChanged();
  void shakeReversalsChanged();
  void shakeWindowMsChanged();
  void shakeMinDistancePxChanged();
  void enableEdgeZoneChanged();
  void edgeAnchorChanged();
  void edgeStripWidthPxChanged();
  void edgeHoverDwellMsChanged();
  void spawnNearCursorChanged();
  void defaultDragActionChanged();
  void autoClearAfterDragOutChanged();
  void autoHideAfterDragOutChanged();
  void persistSessionChanged();
  void enableBlurChanged();
  void pinnedChanged();
  void defaultArchiveFormatChanged();
  void archiveOutputDirChanged();
  void zstdCompressionLevelChanged();
  void pathCopyFormatChanged();
  void kdeConnectModeChanged();
  void customActionsChanged();
  void edgeConfigChanged();

private:
  void load();
  void save();
  void syncKWinShakeConfig();
  bool hasSystemdUserUnit() const;
  QString autostartDesktopPath() const;
  bool isXdgAutostartEnabled() const;
  bool writeXdgAutostartFile() const;
  void removeXdgAutostartFile() const;
  void loadCustomActions();
  void reloadCustomActionsFromDisk();
  void refreshCustomActionWatcher();
  bool writeCustomActionFile(const QVariantMap &entry) const;
  void removeCustomActionFile(const QString &id) const;
  static QVariantList defaultCustomActions();
  static QString normalizeOutputBehavior(const QString &behavior);

  KSharedConfig::Ptr m_config;
  QString m_customActionsDir;
  QFileSystemWatcher *m_actionsWatcher = nullptr;
  bool m_suppressWatcherReload = false;
  bool m_syncKWinOnSave = true;
  QString m_autostartDirOverride;
  bool m_forceXdgAutostartForTesting = false;
  bool m_autostart = false;
  bool m_onboardingDismissed = false;
  bool m_enableIpc = true;

  bool m_enableGlobalShortcut = true;
  bool m_autoSummonOnClipboard = false;
  bool m_enableCursorShake = true;
  int m_shakeReversals = 3;
  int m_shakeWindowMs = 500;
  int m_shakeMinDistancePx = 40;
  bool m_enableEdgeZone = true;
  QString m_edgeAnchor = QStringLiteral("right");
  int m_edgeStripWidthPx = 10;
  int m_edgeHoverDwellMs = 260;
  bool m_spawnNearCursor = true;
  QString m_defaultDragAction = QStringLiteral("copy");
  bool m_autoClearAfterDragOut = false;
  bool m_autoHideAfterDragOut = true;
  bool m_persistSession = false;
  bool m_enableBlur = true;
  bool m_pinned = false;
  QString m_defaultArchiveFormat = QStringLiteral("tar.zst");
  QString m_archiveOutputDir;
  int m_zstdCompressionLevel = 6;
  QString m_pathCopyFormat = QStringLiteral("newline");
  QString m_kdeConnectMode = QStringLiteral("picker");
  QVariantList m_customActions;
};
