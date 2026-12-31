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
