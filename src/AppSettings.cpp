#include "AppSettings.h"

#include <KConfigGroup>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>
#include <QUuid>
#include <algorithm>

AppSettings::AppSettings(const QString &configName, bool syncKWinOnSave, QObject *parent)
  : QObject(parent)
  , m_config(KSharedConfig::openConfig(configName))
  , m_syncKWinOnSave(syncKWinOnSave)
{
  const QFileInfo cfgInfo(configName);
  if (cfgInfo.isAbsolute()) {
    m_customActionsDir = cfgInfo.absolutePath() + QStringLiteral("/actions");
  } else {
    const QString cfgRoot = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    m_customActionsDir = (cfgRoot.isEmpty() ? QDir::homePath() + QStringLiteral("/.config") : cfgRoot)
      + QStringLiteral("/kdropshelf/actions");
  }
  const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
  m_archiveOutputDir = downloads.isEmpty() ? QDir::homePath() : downloads;
  m_actionsWatcher = new QFileSystemWatcher(this);
  connect(m_actionsWatcher, &QFileSystemWatcher::directoryChanged, this, [this]() {
    if (!m_suppressWatcherReload) {
      reloadCustomActionsFromDisk();
    }
  });
  connect(m_actionsWatcher, &QFileSystemWatcher::fileChanged, this, [this]() {
    if (!m_suppressWatcherReload) {
      reloadCustomActionsFromDisk();
    }
  });
  load();
  syncKWinShakeConfig();
  refreshAutostartState();
}

void AppSettings::load() {
  const KConfigGroup general = m_config->group(QStringLiteral("General"));
  m_onboardingDismissed = general.readEntry(QStringLiteral("OnboardingDismissed"), false);
  m_enableIpc = general.readEntry(QStringLiteral("EnableIpc"), true);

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

  loadCustomActions();
}

void AppSettings::save() {
  KConfigGroup general = m_config->group(QStringLiteral("General"));
  general.writeEntry(QStringLiteral("OnboardingDismissed"), m_onboardingDismissed);
  general.writeEntry(QStringLiteral("EnableIpc"), m_enableIpc);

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

void AppSettings::setOnboardingDismissed(bool value) {
  if (m_onboardingDismissed == value) {
    return;
  }
  m_onboardingDismissed = value;
  save();
  Q_EMIT onboardingDismissedChanged();
}

void AppSettings::setEnableIpc(bool value) {
  if (m_enableIpc == value) {
    return;
  }
  m_enableIpc = value;
  save();
  Q_EMIT enableIpcChanged();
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

QString AppSettings::normalizeOutputBehavior(const QString &behavior) {
  const QString b = behavior.trimmed().toLower();
  if (b == QStringLiteral("copy") || b == QStringLiteral("notify") || b == QStringLiteral("none")) {
    return b;
  }
  return QStringLiteral("auto");
}

QVariantList AppSettings::defaultCustomActions() {
  auto makeAction = [](const QString &id,
                       const QString &name,
                       const QString &command,
                       const QString &iconKey,
                       const QString &matchRegex,
                       const QString &outputBehavior) {
    QVariantMap m;
    m.insert(QStringLiteral("id"), id);
    m.insert(QStringLiteral("name"), name);
    m.insert(QStringLiteral("command"), command);
    m.insert(QStringLiteral("enabled"), false);
    m.insert(QStringLiteral("iconKey"), iconKey);
    m.insert(QStringLiteral("matchRegex"), matchRegex);
    m.insert(QStringLiteral("outputBehavior"), outputBehavior);
    return m;
  };
  return {
    makeAction(
      QStringLiteral("preset-0x0"),
      QStringLiteral("Upload to 0x0.st"),
      QStringLiteral("curl -sF file=@%f https://0x0.st"),
      QStringLiteral("cloud-upload"),
      QString(),
      QStringLiteral("auto")
    ),
    makeAction(
      QStringLiteral("preset-optimize-images"),
      QStringLiteral("Optimize Images"),
      QStringLiteral("for f in %F; do magick \"$f\" -strip -quality 82 \"$f\"; done && echo \"Optimized\""),
      QStringLiteral("image-x-generic"),
      QStringLiteral("image/|\\.(png|jpe?g|webp)$"),
      QStringLiteral("notify")
    ),
    makeAction(
      QStringLiteral("preset-kate"),
      QStringLiteral("Open in Kate"),
      QStringLiteral("kate %F"),
      QStringLiteral("document-edit"),
      QString(),
      QStringLiteral("none")
    ),
    makeAction(
      QStringLiteral("preset-sha256"),
      QStringLiteral("Copy SHA-256"),
      QStringLiteral("sha256sum %F"),
      QStringLiteral("security-high"),
      QString(),
      QStringLiteral("copy")
    )
  };
}

void AppSettings::loadCustomActions() {
  QDir dir(m_customActionsDir);
  dir.mkpath(QStringLiteral("."));
  reloadCustomActionsFromDisk();

  if (!m_customActions.isEmpty()) {
    return;
  }

  // Migrate legacy KConfig CustomActionsJson or single CustomActionCommand into per-file JSONs.
  const KConfigGroup actions = m_config->group(QStringLiteral("Actions"));
  QVariantList seed;
  if (actions.hasKey(QStringLiteral("CustomActionsJson"))) {
    const QByteArray rawJson = actions.readEntry(QStringLiteral("CustomActionsJson"), QString()).toUtf8();
    const QJsonDocument doc = QJsonDocument::fromJson(rawJson);
    if (doc.isArray()) {
      for (const QJsonValue &val : doc.array()) {
        if (!val.isObject()) {
          continue;
        }
        const QJsonObject obj = val.toObject();
        QString id = obj.value(QStringLiteral("id")).toString().trimmed();
        if (id.isEmpty()) {
          id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        }
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), id);
        entry.insert(QStringLiteral("name"), obj.value(QStringLiteral("name")).toString());
        entry.insert(QStringLiteral("command"), obj.value(QStringLiteral("command")).toString());
        entry.insert(QStringLiteral("enabled"), obj.value(QStringLiteral("enabled")).toBool(false));
        entry.insert(QStringLiteral("iconKey"), obj.value(QStringLiteral("iconKey")).toString(QStringLiteral("utilities-terminal")));
        entry.insert(QStringLiteral("matchRegex"), obj.value(QStringLiteral("matchRegex")).toString());
        entry.insert(QStringLiteral("outputBehavior"), normalizeOutputBehavior(obj.value(QStringLiteral("outputBehavior")).toString()));
        seed.push_back(entry);
      }
    }
  } else {
    seed = defaultCustomActions();
    const QString legacyName = actions.readEntry(QStringLiteral("CustomActionName"), QStringLiteral("Custom Action")).trimmed();
    const QString legacyCommand = actions.readEntry(QStringLiteral("CustomActionCommand"), QString()).trimmed();
    if (!legacyCommand.isEmpty()) {
      QVariantMap migrated;
      migrated.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
      migrated.insert(QStringLiteral("name"), legacyName.isEmpty() ? QStringLiteral("Custom Action") : legacyName);
      migrated.insert(QStringLiteral("command"), legacyCommand);
      migrated.insert(QStringLiteral("enabled"), true);
      migrated.insert(QStringLiteral("iconKey"), QStringLiteral("utilities-terminal"));
      migrated.insert(QStringLiteral("matchRegex"), QString());
      migrated.insert(QStringLiteral("outputBehavior"), QStringLiteral("auto"));
      seed.prepend(migrated);
    }
  }

  m_suppressWatcherReload = true;
  m_customActions = seed;
  for (qsizetype i = 0; i < m_customActions.size(); ++i) {
    QVariantMap entry = m_customActions.at(i).toMap();
    entry.insert(QStringLiteral("order"), static_cast<int>(i));
    m_customActions[i] = entry;
    writeCustomActionFile(entry);
  }
  m_suppressWatcherReload = false;
  refreshCustomActionWatcher();
}

void AppSettings::reloadCustomActionsFromDisk() {
  QDir dir(m_customActionsDir);
  if (!dir.exists()) {
    return;
  }
  const QFileInfoList files = dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
  QVariantList loaded;
  for (const QFileInfo &fi : files) {
    QFile f(fi.absoluteFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
      continue;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
      continue;
    }
    const QJsonObject obj = doc.object();
    QString id = obj.value(QStringLiteral("id")).toString().trimmed();
    if (id.isEmpty()) {
      id = fi.completeBaseName();
    }
    QVariantMap entry;
    entry.insert(QStringLiteral("id"), id);
    entry.insert(QStringLiteral("name"), obj.value(QStringLiteral("name")).toString());
    entry.insert(QStringLiteral("command"), obj.value(QStringLiteral("command")).toString());
    entry.insert(QStringLiteral("enabled"), obj.value(QStringLiteral("enabled")).toBool(false));
    const QString iconKey = obj.value(QStringLiteral("iconKey")).toString().trimmed();
    entry.insert(QStringLiteral("iconKey"), iconKey.isEmpty() ? QStringLiteral("utilities-terminal") : iconKey);
    entry.insert(QStringLiteral("matchRegex"), obj.value(QStringLiteral("matchRegex")).toString());
    entry.insert(QStringLiteral("outputBehavior"), normalizeOutputBehavior(obj.value(QStringLiteral("outputBehavior")).toString()));
    entry.insert(QStringLiteral("order"), obj.value(QStringLiteral("order")).toInt(10000));
    loaded.push_back(entry);
  }
  std::stable_sort(loaded.begin(), loaded.end(), [](const QVariant &a, const QVariant &b) {
    return a.toMap().value(QStringLiteral("order")).toInt()
         < b.toMap().value(QStringLiteral("order")).toInt();
  });
  if (loaded != m_customActions) {
    m_customActions = loaded;
    Q_EMIT customActionsChanged();
  }
  refreshCustomActionWatcher();
}

void AppSettings::refreshCustomActionWatcher() {
  if (!m_actionsWatcher) {
    return;
  }
  const QStringList existingDirs = m_actionsWatcher->directories();
  if (!existingDirs.isEmpty()) {
    m_actionsWatcher->removePaths(existingDirs);
  }
  const QStringList existingFiles = m_actionsWatcher->files();
  if (!existingFiles.isEmpty()) {
    m_actionsWatcher->removePaths(existingFiles);
  }
  QDir dir(m_customActionsDir);
  if (!dir.exists()) {
    return;
  }
  m_actionsWatcher->addPath(m_customActionsDir);
  const QFileInfoList files = dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files);
  for (const QFileInfo &fi : files) {
    m_actionsWatcher->addPath(fi.absoluteFilePath());
  }
}

bool AppSettings::writeCustomActionFile(const QVariantMap &entry) const {
  const QString id = entry.value(QStringLiteral("id")).toString().trimmed();
  if (id.isEmpty()) {
    return false;
  }
  QDir().mkpath(m_customActionsDir);
  QJsonObject obj;
  obj.insert(QStringLiteral("id"), id);
  obj.insert(QStringLiteral("name"), entry.value(QStringLiteral("name")).toString());
  obj.insert(QStringLiteral("command"), entry.value(QStringLiteral("command")).toString());
  obj.insert(QStringLiteral("enabled"), entry.value(QStringLiteral("enabled")).toBool());
  const QString iconKey = entry.value(QStringLiteral("iconKey")).toString().trimmed();
  obj.insert(QStringLiteral("iconKey"), iconKey.isEmpty() ? QStringLiteral("utilities-terminal") : iconKey);
  obj.insert(QStringLiteral("matchRegex"), entry.value(QStringLiteral("matchRegex")).toString());
  obj.insert(QStringLiteral("outputBehavior"), normalizeOutputBehavior(entry.value(QStringLiteral("outputBehavior")).toString()));
  obj.insert(QStringLiteral("order"), entry.value(QStringLiteral("order")).toInt());

  QFile f(m_customActionsDir + QLatin1Char('/') + id + QStringLiteral(".json"));
  if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return false;
  }
  f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
  return true;
}

void AppSettings::removeCustomActionFile(const QString &id) const {
  const QString trimmed = id.trimmed();
  if (trimmed.isEmpty()) {
    return;
  }
  QFile::remove(m_customActionsDir + QLatin1Char('/') + trimmed + QStringLiteral(".json"));
}

void AppSettings::openCustomActionsDir() const {
  QDir().mkpath(m_customActionsDir);
  QDesktopServices::openUrl(QUrl::fromLocalFile(m_customActionsDir));
}

QVariantList AppSettings::enabledCustomActions() const {
  QVariantList out;
  for (const QVariant &v : m_customActions) {
    const QVariantMap m = v.toMap();
    if (m.value(QStringLiteral("enabled")).toBool()
        && !m.value(QStringLiteral("command")).toString().trimmed().isEmpty()) {
      QVariantMap copy = m;
      if (copy.value(QStringLiteral("name")).toString().trimmed().isEmpty()) {
        copy.insert(QStringLiteral("name"), QStringLiteral("Custom Action"));
      }
      out.push_back(copy);
    }
  }
  return out;
}

bool AppSettings::hasEnabledCustomActions() const {
  return !enabledCustomActions().isEmpty();
}

QVariantMap AppSettings::customActionById(const QString &id) const {
  for (const QVariant &v : m_customActions) {
    const QVariantMap m = v.toMap();
    if (m.value(QStringLiteral("id")).toString() == id) {
      return m;
    }
  }
  return {};
}

void AppSettings::addCustomAction(const QString &name,
                                  const QString &command,
                                  bool enabled,
                                  const QString &iconKey,
                                  const QString &matchRegex,
                                  const QString &outputBehavior) {
  QVariantMap entry;
  entry.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
  entry.insert(QStringLiteral("name"), name.trimmed().isEmpty()
                                         ? QStringLiteral("Custom Action %1").arg(m_customActions.size() + 1)
                                         : name.trimmed());
  entry.insert(QStringLiteral("command"), command.trimmed());
  entry.insert(QStringLiteral("enabled"), enabled);
  entry.insert(QStringLiteral("iconKey"), iconKey.trimmed().isEmpty() ? QStringLiteral("utilities-terminal") : iconKey.trimmed());
  entry.insert(QStringLiteral("matchRegex"), matchRegex.trimmed());
  entry.insert(QStringLiteral("outputBehavior"), normalizeOutputBehavior(outputBehavior));
  entry.insert(QStringLiteral("order"), static_cast<int>(m_customActions.size()));
  m_suppressWatcherReload = true;
  m_customActions.push_back(entry);
  writeCustomActionFile(entry);
  m_suppressWatcherReload = false;
  refreshCustomActionWatcher();
  Q_EMIT customActionsChanged();
}

void AppSettings::updateCustomAction(int index,
                                     const QString &name,
                                     const QString &command,
                                     bool enabled,
                                     const QString &iconKey,
                                     const QString &matchRegex,
                                     const QString &outputBehavior,
                                     bool updateMetadata) {
  if (index < 0 || index >= m_customActions.size()) {
    return;
  }
  QVariantMap entry = m_customActions.at(index).toMap();
  const QString cleanedName = name.trimmed();
  const QString cleanedCmd = command.trimmed();
  const QString existingIcon = entry.value(QStringLiteral("iconKey")).toString().trimmed();
  const QString nextIcon = updateMetadata
    ? (iconKey.trimmed().isEmpty() ? QStringLiteral("utilities-terminal") : iconKey.trimmed())
    : (existingIcon.isEmpty() ? QStringLiteral("utilities-terminal") : existingIcon);
  const QString nextRegex = updateMetadata
    ? matchRegex.trimmed()
    : entry.value(QStringLiteral("matchRegex")).toString();
  const QString nextBehavior = updateMetadata
    ? normalizeOutputBehavior(outputBehavior)
    : normalizeOutputBehavior(entry.value(QStringLiteral("outputBehavior")).toString());

  if (entry.value(QStringLiteral("name")).toString() == cleanedName
      && entry.value(QStringLiteral("command")).toString() == cleanedCmd
      && entry.value(QStringLiteral("enabled")).toBool() == enabled
      && entry.value(QStringLiteral("iconKey")).toString() == nextIcon
      && entry.value(QStringLiteral("matchRegex")).toString() == nextRegex
      && entry.value(QStringLiteral("outputBehavior")).toString() == nextBehavior) {
    return;
  }
  entry.insert(QStringLiteral("name"), cleanedName);
  entry.insert(QStringLiteral("command"), cleanedCmd);
  entry.insert(QStringLiteral("enabled"), enabled);
  entry.insert(QStringLiteral("iconKey"), nextIcon);
  entry.insert(QStringLiteral("matchRegex"), nextRegex);
  entry.insert(QStringLiteral("outputBehavior"), nextBehavior);
  m_suppressWatcherReload = true;
  m_customActions[index] = entry;
  writeCustomActionFile(entry);
  m_suppressWatcherReload = false;
  refreshCustomActionWatcher();
  Q_EMIT customActionsChanged();
}

void AppSettings::setCustomActionEnabled(int index, bool enabled) {
  if (index < 0 || index >= m_customActions.size()) {
    return;
  }
  QVariantMap entry = m_customActions.at(index).toMap();
  if (entry.value(QStringLiteral("enabled")).toBool() == enabled) {
    return;
  }
  entry.insert(QStringLiteral("enabled"), enabled);
  m_suppressWatcherReload = true;
  m_customActions[index] = entry;
  writeCustomActionFile(entry);
  m_suppressWatcherReload = false;
  Q_EMIT customActionsChanged();
}

void AppSettings::removeCustomAction(int index) {
  if (index < 0 || index >= m_customActions.size()) {
    return;
  }
  const QString id = m_customActions.at(index).toMap().value(QStringLiteral("id")).toString();
  m_suppressWatcherReload = true;
  m_customActions.removeAt(index);
  removeCustomActionFile(id);
  m_suppressWatcherReload = false;
  refreshCustomActionWatcher();
  Q_EMIT customActionsChanged();
}

void AppSettings::resetDefaults() {
  setEnableIpc(true);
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
  m_customActions = defaultCustomActions();
  save();
  Q_EMIT customActionsChanged();
}

void AppSettings::reload() {
  const bool oldOnboarding = m_onboardingDismissed;
  const bool oldEnableIpc = m_enableIpc;
  const bool oldShortcut = m_enableGlobalShortcut;
  const bool oldClipboard = m_autoSummonOnClipboard;
  const bool oldShake = m_enableCursorShake;
  const int oldShakeRev = m_shakeReversals;
  const int oldShakeWin = m_shakeWindowMs;
  const int oldShakeDist = m_shakeMinDistancePx;
  const bool oldEdge = m_enableEdgeZone;
  const QString oldAnchor = m_edgeAnchor;
  const int oldStrip = m_edgeStripWidthPx;
  const int oldDwell = m_edgeHoverDwellMs;
  const bool oldSpawn = m_spawnNearCursor;
  const QString oldDrag = m_defaultDragAction;
  const bool oldAutoClear = m_autoClearAfterDragOut;
  const bool oldAutoHide = m_autoHideAfterDragOut;
  const bool oldPersist = m_persistSession;
  const bool oldBlur = m_enableBlur;
  const bool oldPinned = m_pinned;
  const QString oldArchive = m_defaultArchiveFormat;
  const QString oldArchiveDir = m_archiveOutputDir;
  const int oldZstd = m_zstdCompressionLevel;
  const QString oldPathFmt = m_pathCopyFormat;
  const QString oldKdeConnect = m_kdeConnectMode;

  m_config->reparseConfiguration();
  load();

  bool kwinDirty = false;
  bool edgeDirty = false;
  if (m_onboardingDismissed != oldOnboarding) Q_EMIT onboardingDismissedChanged();
  if (m_enableIpc != oldEnableIpc) Q_EMIT enableIpcChanged();
  if (m_enableGlobalShortcut != oldShortcut) Q_EMIT enableGlobalShortcutChanged();
  if (m_autoSummonOnClipboard != oldClipboard) Q_EMIT autoSummonOnClipboardChanged();
  if (m_enableCursorShake != oldShake) { kwinDirty = true; Q_EMIT enableCursorShakeChanged(); }
  if (m_shakeReversals != oldShakeRev) { kwinDirty = true; Q_EMIT shakeReversalsChanged(); }
  if (m_shakeWindowMs != oldShakeWin) { kwinDirty = true; Q_EMIT shakeWindowMsChanged(); }
  if (m_shakeMinDistancePx != oldShakeDist) { kwinDirty = true; Q_EMIT shakeMinDistancePxChanged(); }
  if (m_enableEdgeZone != oldEdge) { edgeDirty = true; Q_EMIT enableEdgeZoneChanged(); }
  if (m_edgeAnchor != oldAnchor) { edgeDirty = true; Q_EMIT edgeAnchorChanged(); }
  if (m_edgeStripWidthPx != oldStrip) { edgeDirty = true; Q_EMIT edgeStripWidthPxChanged(); }
  if (m_edgeHoverDwellMs != oldDwell) { edgeDirty = true; Q_EMIT edgeHoverDwellMsChanged(); }
  if (m_spawnNearCursor != oldSpawn) { kwinDirty = true; Q_EMIT spawnNearCursorChanged(); }
  if (m_defaultDragAction != oldDrag) Q_EMIT defaultDragActionChanged();
  if (m_autoClearAfterDragOut != oldAutoClear) Q_EMIT autoClearAfterDragOutChanged();
  if (m_autoHideAfterDragOut != oldAutoHide) Q_EMIT autoHideAfterDragOutChanged();
  if (m_persistSession != oldPersist) Q_EMIT persistSessionChanged();
  if (m_enableBlur != oldBlur) Q_EMIT enableBlurChanged();
  if (m_pinned != oldPinned) Q_EMIT pinnedChanged();
  if (m_defaultArchiveFormat != oldArchive) Q_EMIT defaultArchiveFormatChanged();
  if (m_archiveOutputDir != oldArchiveDir) Q_EMIT archiveOutputDirChanged();
  if (m_zstdCompressionLevel != oldZstd) Q_EMIT zstdCompressionLevelChanged();
  if (m_pathCopyFormat != oldPathFmt) Q_EMIT pathCopyFormatChanged();
  if (m_kdeConnectMode != oldKdeConnect) Q_EMIT kdeConnectModeChanged();
  if (edgeDirty) Q_EMIT edgeConfigChanged();
  if (kwinDirty) syncKWinShakeConfig();
  Q_EMIT customActionsChanged();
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
      << "Icon=kdropshelf\n"
      << "StartupNotify=false\n"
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

  bool enabled = isXdgAutostartEnabled();
  if (enabled) {
    // Self-heal stale Exec= paths (e.g. after switching from ~/.local/bin to /usr/bin)
    const QString currentExec = QCoreApplication::applicationFilePath();
    if (!currentExec.isEmpty() && QFileInfo::exists(currentExec)) {
      QFile file(autostartDesktopPath());
      if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString content = QString::fromUtf8(file.readAll());
        file.close();
        for (const QString &rawLine : content.split(QLatin1Char('\n'))) {
          const QString line = rawLine.trimmed();
          if (line.startsWith(QStringLiteral("Exec="))) {
            const QString recordedExec = line.mid(5).trimmed();
            if (recordedExec != currentExec
                && (!m_autostartDirOverride.isEmpty() || !QFileInfo::exists(recordedExec))) {
              writeXdgAutostartFile();
            }
            break;
          }
        }
      }
    }
  }
  if (!enabled && hasSystemdUserUnit()) {
    const QString systemctl = QStandardPaths::findExecutable(QStringLiteral("systemctl"));
    QProcess proc;
    proc.start(systemctl, {QStringLiteral("--user"), QStringLiteral("is-enabled"), QStringLiteral("kdropshelf.service")});
    if (proc.waitForFinished(1500) && proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0) {
      enabled = true;
    }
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

  // Standard XDG Autostart (~/.config/autostart/org.kde.kdropshelf.desktop) is the default
  // and needs no systemd; disable any legacy kdropshelf.service unit to prevent double-launch.
  if (value) {
    writeXdgAutostartFile();
  } else {
    removeXdgAutostartFile();
  }

  if (hasSystemdUserUnit()) {
    const QString systemctl = QStandardPaths::findExecutable(QStringLiteral("systemctl"));
    QProcess proc;
    proc.start(systemctl, {QStringLiteral("--user"), QStringLiteral("disable"), QStringLiteral("kdropshelf.service")});
    if (!proc.waitForFinished(3000)) {
      proc.kill();
      proc.waitForFinished(200);
    }
  }

  refreshAutostartState();
}
