#include "AppSettings.h"

#include <KConfigGroup>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>
#include <algorithm>

AppSettings::AppSettings(const QString &configName, bool syncKWinOnSave, QObject *parent)
  : QObject(parent)
  , m_config(KSharedConfig::openConfig(configName))
  , m_syncKWinOnSave(syncKWinOnSave)
{
  const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
  m_archiveOutputDir = downloads.isEmpty() ? QDir::homePath() : downloads;
  load();
  syncKWinShakeConfig();
  refreshAutostartState();
}

void AppSettings::load() {
  const KConfigGroup triggers = m_config->group(QStringLiteral("Triggers"));
  m_enableGlobalShortcut = triggers.readEntry(QStringLiteral("EnableGlobalShortcut"), true);
  m_autoSummonOnClipboard = triggers.readEntry(QStringLiteral("AutoSummonOnClipboard"), false);
  m_enableCursorShake = triggers.readEntry(QStringLiteral("EnableCursorShake"), true);
  m_shakeReversals = std::clamp(triggers.readEntry(QStringLiteral("ShakeReversals"), 3), 2, 10);
  m_shakeWindowMs = std::clamp(triggers.readEntry(QStringLiteral("ShakeWindowMs"), 500), 150, 1500);
  m_shakeMinDistancePx = std::clamp(triggers.readEntry(QStringLiteral("ShakeMinDistancePx"), 40), 15, 300);
  m_enableEdgeZone = triggers.readEntry(QStringLiteral("EnableEdgeZone"), true);
  m_edgeAnchor = triggers.readEntry(QStringLiteral("EdgeAnchor"), QStringLiteral("right"));
  if (m_edgeAnchor != QStringLiteral("right") && m_edgeAnchor != QStringLiteral("left") && m_edgeAnchor != QStringLiteral("top")) {
    m_edgeAnchor = QStringLiteral("right");
  }
  m_edgeStripWidthPx = std::clamp(triggers.readEntry(QStringLiteral("EdgeStripWidthPx"), 10), 4, 32);
  m_edgeHoverDwellMs = std::clamp(triggers.readEntry(QStringLiteral("EdgeHoverDwellMs"), 260), 50, 1500);

  const KConfigGroup shelf = m_config->group(QStringLiteral("Shelf"));
  m_spawnNearCursor = shelf.readEntry(QStringLiteral("SpawnNearCursor"), true);
  m_defaultDragAction = shelf.readEntry(QStringLiteral("DefaultDragAction"), QStringLiteral("copy"));
  if (m_defaultDragAction != QStringLiteral("copy") && m_defaultDragAction != QStringLiteral("move")) {
    m_defaultDragAction = QStringLiteral("copy");
  }
  m_autoClearAfterDragOut = shelf.readEntry(QStringLiteral("AutoClearAfterDragOut"), false);
  m_autoHideAfterDragOut = shelf.readEntry(QStringLiteral("AutoHideAfterDragOut"), true);
  m_persistSession = shelf.readEntry(QStringLiteral("PersistSession"), false);
  m_enableBlur = shelf.readEntry(QStringLiteral("EnableBlur"), true);
  m_pinned = shelf.readEntry(QStringLiteral("Pinned"), false);

  const KConfigGroup actions = m_config->group(QStringLiteral("Actions"));
  m_defaultArchiveFormat = actions.readEntry(QStringLiteral("DefaultArchiveFormat"), QStringLiteral("tar.zst"));
  if (m_defaultArchiveFormat != QStringLiteral("tar.zst") && m_defaultArchiveFormat != QStringLiteral("zip")) {
    m_defaultArchiveFormat = QStringLiteral("tar.zst");
  }
  m_archiveOutputDir = actions.readEntry(QStringLiteral("ArchiveOutputDir"), m_archiveOutputDir);
  m_zstdCompressionLevel = std::clamp(actions.readEntry(QStringLiteral("ZstdCompressionLevel"), 6), 1, 19);
  m_pathCopyFormat = actions.readEntry(QStringLiteral("PathCopyFormat"), QStringLiteral("newline"));
  m_kdeConnectMode = actions.readEntry(QStringLiteral("KdeConnectMode"), QStringLiteral("picker"));
  m_customActionName = actions.readEntry(QStringLiteral("CustomActionName"), QStringLiteral("Custom Action"));
  m_customActionCommand = actions.readEntry(QStringLiteral("CustomActionCommand"), QString());
}

void AppSettings::save() {
  KConfigGroup triggers = m_config->group(QStringLiteral("Triggers"));
  triggers.writeEntry(QStringLiteral("EnableGlobalShortcut"), m_enableGlobalShortcut);
  triggers.writeEntry(QStringLiteral("AutoSummonOnClipboard"), m_autoSummonOnClipboard);
  triggers.writeEntry(QStringLiteral("EnableCursorShake"), m_enableCursorShake);
  triggers.writeEntry(QStringLiteral("ShakeReversals"), m_shakeReversals);
  triggers.writeEntry(QStringLiteral("ShakeWindowMs"), m_shakeWindowMs);
  triggers.writeEntry(QStringLiteral("ShakeMinDistancePx"), m_shakeMinDistancePx);
  triggers.writeEntry(QStringLiteral("EnableEdgeZone"), m_enableEdgeZone);
  triggers.writeEntry(QStringLiteral("EdgeAnchor"), m_edgeAnchor);
  triggers.writeEntry(QStringLiteral("EdgeStripWidthPx"), m_edgeStripWidthPx);
  triggers.writeEntry(QStringLiteral("EdgeHoverDwellMs"), m_edgeHoverDwellMs);

  KConfigGroup shelf = m_config->group(QStringLiteral("Shelf"));
  shelf.writeEntry(QStringLiteral("SpawnNearCursor"), m_spawnNearCursor);
  shelf.writeEntry(QStringLiteral("DefaultDragAction"), m_defaultDragAction);
  shelf.writeEntry(QStringLiteral("AutoClearAfterDragOut"), m_autoClearAfterDragOut);
  shelf.writeEntry(QStringLiteral("AutoHideAfterDragOut"), m_autoHideAfterDragOut);
  shelf.writeEntry(QStringLiteral("PersistSession"), m_persistSession);
  shelf.writeEntry(QStringLiteral("EnableBlur"), m_enableBlur);
  shelf.writeEntry(QStringLiteral("Pinned"), m_pinned);

  KConfigGroup actions = m_config->group(QStringLiteral("Actions"));
  actions.writeEntry(QStringLiteral("DefaultArchiveFormat"), m_defaultArchiveFormat);
  actions.writeEntry(QStringLiteral("ArchiveOutputDir"), m_archiveOutputDir);
  actions.writeEntry(QStringLiteral("ZstdCompressionLevel"), m_zstdCompressionLevel);
  actions.writeEntry(QStringLiteral("PathCopyFormat"), m_pathCopyFormat);
  actions.writeEntry(QStringLiteral("KdeConnectMode"), m_kdeConnectMode);
  actions.writeEntry(QStringLiteral("CustomActionName"), m_customActionName);
  actions.writeEntry(QStringLiteral("CustomActionCommand"), m_customActionCommand);

  m_config->sync();
}

void AppSettings::syncKWinShakeConfig() {
  if (!m_syncKWinOnSave) {
    return;
  }

  auto kwinCfg = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
  KConfigGroup plugins = kwinCfg->group(QStringLiteral("Plugins"));
  plugins.writeEntry(QStringLiteral("kdropshelf-shakeEnabled"), m_enableCursorShake || m_spawnNearCursor);

  KConfigGroup scriptCfg = kwinCfg->group(QStringLiteral("Script-kdropshelf-shake"));
  scriptCfg.writeEntry(QStringLiteral("enabled"), m_enableCursorShake);
  scriptCfg.writeEntry(QStringLiteral("trackCursor"), m_spawnNearCursor);
  scriptCfg.writeEntry(QStringLiteral("reversals"), m_shakeReversals);
  scriptCfg.writeEntry(QStringLiteral("windowMs"), m_shakeWindowMs);
  scriptCfg.writeEntry(QStringLiteral("minDistancePx"), m_shakeMinDistancePx);
  kwinCfg->sync();

  QDBusMessage msg = QDBusMessage::createMethodCall(
    QStringLiteral("org.kde.KWin"),
    QStringLiteral("/KWin"),
    QStringLiteral("org.kde.KWin"),
    QStringLiteral("reconfigure")
  );
  QDBusConnection::sessionBus().asyncCall(msg);
}

void AppSettings::setEnableGlobalShortcut(bool value) {
  if (m_enableGlobalShortcut == value) {
    return;
  }
  m_enableGlobalShortcut = value;
  save();
  Q_EMIT enableGlobalShortcutChanged();
}

void AppSettings::setAutoSummonOnClipboard(bool value) {
  if (m_autoSummonOnClipboard == value) {
    return;
  }
  m_autoSummonOnClipboard = value;
  save();
  Q_EMIT autoSummonOnClipboardChanged();
}

void AppSettings::setEnableCursorShake(bool value) {
  if (m_enableCursorShake == value) {
    return;
  }
  m_enableCursorShake = value;
  save();
  syncKWinShakeConfig();
  Q_EMIT enableCursorShakeChanged();
}

void AppSettings::setShakeReversals(int value) {
  const int clamped = std::clamp(value, 2, 10);
  if (m_shakeReversals == clamped) {
    return;
  }
  m_shakeReversals = clamped;
  save();
  syncKWinShakeConfig();
  Q_EMIT shakeReversalsChanged();
}

void AppSettings::setShakeWindowMs(int value) {
  const int clamped = std::clamp(value, 150, 1500);
  if (m_shakeWindowMs == clamped) {
    return;
  }
  m_shakeWindowMs = clamped;
  save();
  syncKWinShakeConfig();
  Q_EMIT shakeWindowMsChanged();
}

void AppSettings::setShakeMinDistancePx(int value) {
  const int clamped = std::clamp(value, 15, 300);
  if (m_shakeMinDistancePx == clamped) {
    return;
  }
  m_shakeMinDistancePx = clamped;
  save();
  syncKWinShakeConfig();
  Q_EMIT shakeMinDistancePxChanged();
}

void AppSettings::setEnableEdgeZone(bool value) {
  if (m_enableEdgeZone == value) {
    return;
  }
  m_enableEdgeZone = value;
  save();
  Q_EMIT enableEdgeZoneChanged();
  Q_EMIT edgeConfigChanged();
}

void AppSettings::setEdgeAnchor(const QString &value) {
  if (value != QStringLiteral("right") && value != QStringLiteral("left") && value != QStringLiteral("top")) {
    return;
  }
  if (m_edgeAnchor == value) {
    return;
  }
  m_edgeAnchor = value;
  save();
  Q_EMIT edgeAnchorChanged();
  Q_EMIT edgeConfigChanged();
}

void AppSettings::setEdgeStripWidthPx(int value) {
  const int clamped = std::clamp(value, 4, 32);
  if (m_edgeStripWidthPx == clamped) {
    return;
  }
  m_edgeStripWidthPx = clamped;
  save();
  Q_EMIT edgeStripWidthPxChanged();
  Q_EMIT edgeConfigChanged();
}

void AppSettings::setEdgeHoverDwellMs(int value) {
  const int clamped = std::clamp(value, 50, 1500);
  if (m_edgeHoverDwellMs == clamped) {
    return;
  }
  m_edgeHoverDwellMs = clamped;
  save();
  Q_EMIT edgeHoverDwellMsChanged();
}

void AppSettings::setSpawnNearCursor(bool value) {
  if (m_spawnNearCursor == value) {
    return;
  }
  m_spawnNearCursor = value;
  save();
  syncKWinShakeConfig();
  Q_EMIT spawnNearCursorChanged();
}

void AppSettings::setDefaultDragAction(const QString &value) {
  if (value != QStringLiteral("copy") && value != QStringLiteral("move")) {
    return;
  }
  if (m_defaultDragAction == value) {
    return;
  }
  m_defaultDragAction = value;
  save();
  Q_EMIT defaultDragActionChanged();
}

void AppSettings::setAutoClearAfterDragOut(bool value) {
  if (m_autoClearAfterDragOut == value) {
    return;
  }
  m_autoClearAfterDragOut = value;
  save();
  Q_EMIT autoClearAfterDragOutChanged();
}

void AppSettings::setAutoHideAfterDragOut(bool value) {
  if (m_autoHideAfterDragOut == value) {
    return;
  }
  m_autoHideAfterDragOut = value;
  save();
  Q_EMIT autoHideAfterDragOutChanged();
}

void AppSettings::setPersistSession(bool value) {
  if (m_persistSession == value) {
    return;
  }
  m_persistSession = value;
  save();
  Q_EMIT persistSessionChanged();
}

void AppSettings::setEnableBlur(bool value) {
  if (m_enableBlur == value) {
    return;
  }
  m_enableBlur = value;
  save();
  Q_EMIT enableBlurChanged();
}

void AppSettings::setPinned(bool value) {
  if (m_pinned == value) {
    return;
  }
  m_pinned = value;
  save();
  Q_EMIT pinnedChanged();
}

void AppSettings::setDefaultArchiveFormat(const QString &value) {
  if (value != QStringLiteral("tar.zst") && value != QStringLiteral("zip")) {
    return;
  }
  if (m_defaultArchiveFormat == value) {
    return;
  }
  m_defaultArchiveFormat = value;
  save();
  Q_EMIT defaultArchiveFormatChanged();
}

void AppSettings::setArchiveOutputDir(const QString &value) {
  if (value.isEmpty() || m_archiveOutputDir == value) {
    return;
  }
  m_archiveOutputDir = value;
  save();
  Q_EMIT archiveOutputDirChanged();
}

void AppSettings::setZstdCompressionLevel(int value) {
  const int clamped = std::clamp(value, 1, 19);
  if (m_zstdCompressionLevel == clamped) {
    return;
  }
  m_zstdCompressionLevel = clamped;
  save();
  Q_EMIT zstdCompressionLevelChanged();
}

void AppSettings::setPathCopyFormat(const QString &value) {
  if (value != QStringLiteral("newline") && value != QStringLiteral("quoted") && value != QStringLiteral("uri")) {
    return;
  }
  if (m_pathCopyFormat == value) {
    return;
  }
  m_pathCopyFormat = value;
  save();
  Q_EMIT pathCopyFormatChanged();
}

void AppSettings::setKdeConnectMode(const QString &value) {
  if (value != QStringLiteral("picker") && value != QStringLiteral("auto-first")) {
    return;
  }
  if (m_kdeConnectMode == value) {
    return;
  }
  m_kdeConnectMode = value;
  save();
  Q_EMIT kdeConnectModeChanged();
}

void AppSettings::setCustomActionName(const QString &value) {
  const QString cleaned = value.trimmed().isEmpty() ? QStringLiteral("Custom Action") : value.trimmed();
  if (m_customActionName == cleaned) {
    return;
  }
  m_customActionName = cleaned;
  save();
  Q_EMIT customActionNameChanged();
}

void AppSettings::setCustomActionCommand(const QString &value) {
  const QString cleaned = value.trimmed();
  if (m_customActionCommand == cleaned) {
    return;
  }
  m_customActionCommand = cleaned;
  save();
  Q_EMIT customActionCommandChanged();
}

void AppSettings::resetDefaults() {
  setEnableGlobalShortcut(true);
  setAutoSummonOnClipboard(false);
  setEnableCursorShake(true);
  setShakeReversals(3);
  setShakeWindowMs(500);
  setShakeMinDistancePx(40);
  setEnableEdgeZone(true);
  setEdgeAnchor(QStringLiteral("right"));
  setEdgeStripWidthPx(10);
  setEdgeHoverDwellMs(260);
  setSpawnNearCursor(true);
  setDefaultDragAction(QStringLiteral("copy"));
  setAutoClearAfterDragOut(false);
  setAutoHideAfterDragOut(true);
  setPersistSession(false);
  setEnableBlur(true);
  setPinned(false);
  setDefaultArchiveFormat(QStringLiteral("tar.zst"));
  const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
  setArchiveOutputDir(downloads.isEmpty() ? QDir::homePath() : downloads);
  setZstdCompressionLevel(6);
  setPathCopyFormat(QStringLiteral("newline"));
  setKdeConnectMode(QStringLiteral("picker"));
  setCustomActionName(QStringLiteral("Custom Action"));
  setCustomActionCommand(QString());
}

void AppSettings::openGlobalShortcutsKcm() {
  QProcess::startDetached(QStringLiteral("kcmshell6"), {QStringLiteral("kcm_keys")});
}

void AppSettings::setAutostartOverrideForTesting(const QString &autostartDir, bool forceXdgFallback) {
  m_autostartDirOverride = autostartDir;
  m_forceXdgAutostartForTesting = forceXdgFallback;
  refreshAutostartState();
}

QString AppSettings::autostartDesktopPath() const {
  if (!m_autostartDirOverride.isEmpty()) {
    return QDir(m_autostartDirOverride).filePath(QStringLiteral("org.kde.kdropshelf.desktop"));
  }
  const QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
  const QString base = configDir.isEmpty() ? QDir::home().filePath(QStringLiteral(".config")) : configDir;
  return QDir(base).filePath(QStringLiteral("autostart/org.kde.kdropshelf.desktop"));
}

bool AppSettings::hasSystemdUserUnit() const {
  if (m_forceXdgAutostartForTesting) {
    return false;
  }
  if (!m_syncKWinOnSave && m_autostartDirOverride.isEmpty()) {
    return false;
  }
  const QString systemctl = QStandardPaths::findExecutable(QStringLiteral("systemctl"));
  if (systemctl.isEmpty()) {
    return false;
  }
  QProcess proc;
  proc.start(systemctl, {QStringLiteral("--user"), QStringLiteral("cat"), QStringLiteral("kdropshelf.service")});
  if (!proc.waitForFinished(1500)) {
    proc.kill();
    proc.waitForFinished(200);
    return false;
  }
  return proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0;
}

bool AppSettings::isXdgAutostartEnabled() const {
  QFile file(autostartDesktopPath());
  if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    return false;
  }
  const QString content = QString::fromUtf8(file.readAll());
  const QStringList lines = content.split(QLatin1Char('\n'));
  for (const QString &rawLine : lines) {
    const QString line = rawLine.trimmed();
    if (line.compare(QStringLiteral("Hidden=true"), Qt::CaseInsensitive) == 0) {
      return false;
    }
  }
  return true;
}

bool AppSettings::writeXdgAutostartFile() const {
  const QString desktopPath = autostartDesktopPath();
  QDir().mkpath(QFileInfo(desktopPath).absolutePath());
  QFile file(desktopPath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
    return false;
  }
  QString execPath = QCoreApplication::applicationFilePath();
  if (execPath.isEmpty()) {
    execPath = QStringLiteral("kdropshelf");
  }
  QTextStream out(&file);
  out << "[Desktop Entry]\n"
      << "Type=Application\n"
      << "Name=KDropShelf\n"
      << "GenericName=Floating Drag-and-Drop Shelf\n"
      << "Comment=Dropover-style floating staging shelf for KDE Plasma 6 Wayland\n"
      << "Exec=" << execPath << "\n"
      << "Icon=folder-drag-accept\n"
      << "Terminal=false\n"
      << "X-KDE-autostart-phase=2\n";
  return file.flush();
}

void AppSettings::removeXdgAutostartFile() const {
  QFile::remove(autostartDesktopPath());
}

void AppSettings::refreshAutostartState() {
  if (!m_syncKWinOnSave && m_autostartDirOverride.isEmpty()) {
    return;
  }

  bool enabled = false;
  if (hasSystemdUserUnit()) {
    const QString systemctl = QStandardPaths::findExecutable(QStringLiteral("systemctl"));
    QProcess proc;
    proc.start(systemctl, {QStringLiteral("--user"), QStringLiteral("is-enabled"), QStringLiteral("kdropshelf.service")});
    if (proc.waitForFinished(1500) && proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0) {
      enabled = true;
    } else if (isXdgAutostartEnabled()) {
      enabled = true;
    }
  } else {
    enabled = isXdgAutostartEnabled();
  }

  if (m_autostart != enabled) {
    m_autostart = enabled;
    Q_EMIT autostartChanged();
  }
}

void AppSettings::setAutostart(bool value) {
  if (!m_syncKWinOnSave && m_autostartDirOverride.isEmpty()) {
    if (m_autostart != value) {
      m_autostart = value;
      Q_EMIT autostartChanged();
    }
    return;
  }

  if (hasSystemdUserUnit()) {
    const QString systemctl = QStandardPaths::findExecutable(QStringLiteral("systemctl"));
    QProcess proc;
    proc.start(systemctl, {
      QStringLiteral("--user"),
      value ? QStringLiteral("enable") : QStringLiteral("disable"),
      QStringLiteral("kdropshelf.service")
    });
    if (!proc.waitForFinished(3000)) {
      proc.kill();
      proc.waitForFinished(200);
    }
    removeXdgAutostartFile();
  } else {
    if (value) {
      writeXdgAutostartFile();
    } else {
      removeXdgAutostartFile();
    }
  }

  refreshAutostartState();
}
