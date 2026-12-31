#include "ActionEngine.h"

#include "AppSettings.h"
#include "LanShareServer.h"
#include "QrCode.h"
#include "ShelfModel.h"

#include <KSystemClipboard>

#include <QClipboard>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QMimeData>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QVariantMap>


ActionEngine::ActionEngine(ShelfModel *model, AppSettings *settings, QObject *parent)
  : QObject(parent)
  , m_model(model)
  , m_settings(settings)
  , m_lanServer(new LanShareServer(this))
{
  connect(m_lanServer, &LanShareServer::activeChanged, this, &ActionEngine::lanShareChanged);
  if (m_model) {
    connect(m_model, &ShelfModel::countChanged, this, [this]() {
      if (m_model && m_model->count() == 0 && lanShareActive()) {
        stopLanShare();
      }
    });
    const auto clearSuppressionIfExternal = [this]() {
      if (!isRecentInternalClipboardWrite()) {
        m_suppressedClipboardKey.clear();
      }
    };
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, clearSuppressionIfExternal);
    connect(m_model, &QAbstractItemModel::modelReset, this, clearSuppressionIfExternal);
  }
}

ActionEngine::~ActionEngine() {
  if (m_lanServer) {
    m_lanServer->stop();
  }
}

void ActionEngine::setBusy(bool value) {
  if (m_busy == value) {
    return;
  }
  m_busy = value;
  Q_EMIT busyChanged();
}

QString ActionEngine::resolveOutputDir() const {
  QString dirPath = m_settings ? m_settings->archiveOutputDir() : QString();
  if (dirPath.startsWith(QStringLiteral("~/"))) {
    dirPath = QDir::homePath() + dirPath.mid(1);
  }
  if (dirPath.isEmpty()) {
    dirPath = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
  }
  if (dirPath.isEmpty()) {
    dirPath = QDir::homePath();
  }
  QDir dir(dirPath);
  if (!dir.exists()) {
    dir.mkpath(QStringLiteral("."));
  }
  return dir.absolutePath();
}

QString ActionEngine::shellQuote(const QString &path) {
  QString escaped = path;
  escaped.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
  return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

QString ActionEngine::formatPaths(const QVector<ShelfItem> &items, const QString &format) {
  QStringList entries;
  entries.reserve(items.size());

  for (const ShelfItem &item : items) {
    const QString raw = !item.localPath.isEmpty()
                          ? item.localPath
                          : (item.url.isValid() ? item.url.toString() : item.rawText);
    if (raw.isEmpty()) {
      continue;
    }

    if (format == QStringLiteral("quoted")) {
      entries.push_back(shellQuote(raw));
    } else if (format == QStringLiteral("uri")) {
      if (!item.localPath.isEmpty()) {
        entries.push_back(QUrl::fromLocalFile(item.localPath).toString(QUrl::FullyEncoded));
      } else if (item.url.isValid()) {
        entries.push_back(item.url.toString(QUrl::FullyEncoded));
      } else {
        entries.push_back(raw);
      }
    } else {
      entries.push_back(raw);
    }
  }

  if (format == QStringLiteral("quoted")) {
    return entries.join(QLatin1Char(' '));
  }
  return entries.join(QLatin1Char('\n'));
}

void ActionEngine::createArchive(const QString &formatOverride) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("Shelf is empty"), true);
    return;
  }
  if (m_busy) {
    return;
  }

  const QStringList paths = m_model->materializeEffectiveToLocalPaths();
  if (paths.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No archivable items on shelf"), true);
    return;
  }

  const QString format = !formatOverride.isEmpty()
                           ? formatOverride
                           : (m_settings ? m_settings->defaultArchiveFormat() : QStringLiteral("tar.zst"));
  const QString outDir = resolveOutputDir();
  const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
  const QString ext = (format == QStringLiteral("zip")) ? QStringLiteral("zip") : QStringLiteral("tar.zst");
  const QString outFile = QDir(outDir).filePath(QStringLiteral("KDropShelf-%1.%2").arg(stamp, ext));

  auto *proc = new QProcess(this);
  QString program;
  QStringList args;

  if (format == QStringLiteral("zip")) {
    program = QStringLiteral("zip");
    args << QStringLiteral("-r") << QStringLiteral("-j") << outFile;
    for (const QString &p : paths) {
      args << p;
    }
  } else {
    program = QStringLiteral("tar");
    args << QStringLiteral("--zstd") << QStringLiteral("-cf") << outFile;
    for (const QString &p : paths) {
      const QFileInfo fi(p);
      args << QStringLiteral("-C") << fi.absolutePath() << fi.fileName();
    }
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const int level = m_settings ? m_settings->zstdCompressionLevel() : 6;
    env.insert(QStringLiteral("ZSTD_CLEVEL"), QString::number(level));
    proc->setProcessEnvironment(env);
  }

  setBusy(true);

  connect(proc, &QProcess::finished, this,
          [this, proc, outFile](int exitCode, QProcess::ExitStatus exitStatus) {
            setBusy(false);
            const QString errOut = QString::fromUtf8(proc->readAllStandardError()).trimmed();
            proc->deleteLater();

            if (exitStatus == QProcess::NormalExit && exitCode == 0 && QFileInfo::exists(outFile)) {
              const QUrl url = QUrl::fromLocalFile(outFile);
              if (m_model) {
                m_model->addUrls({url});
              }
              Q_EMIT archiveCreated(url);
              Q_EMIT toastMessage(
                QStringLiteral("Archive created: %1").arg(QFileInfo(outFile).fileName()),
                false
              );
            } else {
              Q_EMIT toastMessage(
                errOut.isEmpty() ? QStringLiteral("Archive creation failed") : errOut,
                true
              );
            }
          });

  connect(proc, &QProcess::errorOccurred, this,
          [this, proc, program](QProcess::ProcessError) {
            setBusy(false);
            proc->deleteLater();
            Q_EMIT toastMessage(
              QStringLiteral("Could not launch %1").arg(program),
              true
            );
          });

  proc->start(program, args);
}

void ActionEngine::refreshKdeConnectDevices() {
  if (m_kdeConnectRefreshInFlight) {
    return;
  }
  m_kdeConnectRefreshInFlight = true;

  auto *proc = new QProcess(this);
  connect(proc, &QProcess::finished, this,
          [this, proc](int exitCode, QProcess::ExitStatus exitStatus) {
            QVariantList devices;
            if (exitStatus == QProcess::NormalExit && exitCode == 0) {
              const QString output = QString::fromUtf8(proc->readAllStandardOutput());
              const QStringList lines = output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
              for (const QString &line : lines) {
                const int spaceIdx = line.indexOf(QLatin1Char(' '));
                if (spaceIdx > 0) {
                  QVariantMap dev;
                  dev.insert(QStringLiteral("id"), line.left(spaceIdx).trimmed());
                  dev.insert(QStringLiteral("name"), line.mid(spaceIdx + 1).trimmed());
                  devices.push_back(dev);
                }
              }
            }
            proc->deleteLater();
            m_kdeConnectRefreshInFlight = false;
            m_kdeConnectDevices = devices;
            Q_EMIT kdeConnectDevicesChanged();

            if (m_pendingAutoShare) {
              m_pendingAutoShare = false;
              if (m_kdeConnectDevices.isEmpty()) {
                Q_EMIT toastMessage(QStringLiteral("No reachable KDE Connect devices"), true);
              } else {
                const QString firstId = m_kdeConnectDevices.first().toMap().value(QStringLiteral("id")).toString();
                shareViaKdeConnect(firstId);
              }
            }
          });

  connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError error) {
    if (error != QProcess::FailedToStart) {
      return;
    }
    proc->deleteLater();
    m_kdeConnectRefreshInFlight = false;
    if (m_pendingAutoShare) {
      m_pendingAutoShare = false;
      Q_EMIT toastMessage(QStringLiteral("No reachable KDE Connect devices"), true);
    }
  });

  proc->start(QStringLiteral("kdeconnect-cli"),
              {QStringLiteral("-a"), QStringLiteral("--id-name-only")});
}

void ActionEngine::shareViaKdeConnect(const QString &deviceId) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("Shelf is empty"), true);
    return;
  }

  if (deviceId.isEmpty()) {
    m_pendingAutoShare = true;
    refreshKdeConnectDevices();
    return;
  }

  QString targetName = deviceId;
  for (const QVariant &v : m_kdeConnectDevices) {
    const QVariantMap map = v.toMap();
    if (map.value(QStringLiteral("id")).toString() == deviceId) {
      targetName = map.value(QStringLiteral("name")).toString();
      break;
    }
  }

  const QStringList paths = m_model->materializeEffectiveToLocalPaths();
  if (paths.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No shareable files on shelf"), true);
    return;
  }

  for (const QString &path : paths) {
    QProcess::startDetached(
      QStringLiteral("kdeconnect-cli"),
      {QStringLiteral("-d"), deviceId, QStringLiteral("--share"), path}
    );
  }

  Q_EMIT toastMessage(
    QStringLiteral("Sent %1 item(s) to %2").arg(paths.size()).arg(targetName),
    false
  );
}

void ActionEngine::openItem(int index) {
  if (!m_model || index < 0 || index >= m_model->count()) {
    return;
  }
  const ShelfItem &item = m_model->items().at(index);
  if (!item.localPath.isEmpty()) {
    QDesktopServices::openUrl(QUrl::fromLocalFile(item.localPath));
  } else if (item.url.isValid()) {
    QDesktopServices::openUrl(item.url);
  } else if (!item.rawText.isEmpty()) {
    writeClipboardText(item.rawText);
    Q_EMIT toastMessage(QStringLiteral("Copied text to clipboard"), false);
  }
}

bool ActionEngine::canShowInFolder(int index) const {
  if (!m_model || index < 0 || index >= m_model->count()) {
    return false;
  }
  const QString &path = m_model->items().at(index).localPath;
  return !path.isEmpty() && QFileInfo::exists(path);
}

void ActionEngine::showInFolder(int index) {
  if (!m_model || index < 0 || index >= m_model->count()) {
    return;
  }
  const ShelfItem &item = m_model->items().at(index);
  if (item.localPath.isEmpty()) {
    return;
  }
  const QFileInfo fi(item.localPath);
  if (!fi.exists()) {
    Q_EMIT toastMessage(QStringLiteral("File no longer exists on disk"), true);
    return;
  }

  QDBusConnection bus = QDBusConnection::sessionBus();
  if (bus.isConnected()) {
    QDBusMessage msg = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.FileManager1"),
      QStringLiteral("/org/freedesktop/FileManager1"),
      QStringLiteral("org.freedesktop.FileManager1"),
      QStringLiteral("ShowItems")
    );
    msg << QStringList{QUrl::fromLocalFile(fi.absoluteFilePath()).toString(QUrl::FullyEncoded)}
        << QString();
    const QDBusMessage reply = bus.call(msg, QDBus::NoBlock);
    if (reply.type() != QDBusMessage::ErrorMessage) {
      return;
    }
  }

  const QString parentDir = fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath();
  QDesktopServices::openUrl(QUrl::fromLocalFile(parentDir));
}

void ActionEngine::pickAndAddFiles() {
  if (!m_model) {
    return;
  }
  auto *dialog = new QFileDialog();
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setFileMode(QFileDialog::ExistingFiles);
  dialog->setWindowTitle(QStringLiteral("Add Files to KDropShelf"));
  connect(dialog, &QFileDialog::urlsSelected, this, [this](const QList<QUrl> &urls) {
    if (!m_model || urls.isEmpty()) {
      return;
    }
    const int added = m_model->addUrls(urls);
    if (added > 0) {
      Q_EMIT toastMessage(QStringLiteral("Added %1 item(s)").arg(added), false);
    } else {
      Q_EMIT toastMessage(QStringLiteral("Already on shelf"), false);
    }
  });
  dialog->open();
}

QString ActionEngine::saveTextItemAsFile(int index, const QString &extension, const QString &textOverride) {
  if (!m_model || index < 0 || index >= m_model->count()) {
    return {};
  }

  const QString ext = (extension.toLower() == QStringLiteral("md"))
                        ? QStringLiteral("md")
                        : QStringLiteral("txt");

  if (!textOverride.trimmed().isEmpty()) {
    m_model->updateTextAt(index, textOverride);
  }

  const QString content = m_model->rawTextAt(index);
  if (content.trimmed().isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("Text snippet is empty"), true);
    return {};
  }

  const QString outDir = resolveOutputDir();
  const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
  QString outFile = QDir(outDir).filePath(QStringLiteral("snippet-%1.%2").arg(stamp, ext));
  int suffix = 1;
  while (QFileInfo::exists(outFile)) {
    outFile = QDir(outDir).filePath(QStringLiteral("snippet-%1-%2.%3").arg(stamp).arg(suffix++).arg(ext));
  }

  QFile file(outFile);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    Q_EMIT toastMessage(QStringLiteral("Failed to save snippet file"), true);
    return {};
  }
  file.write(content.toUtf8());
  file.close();

  m_model->addUrls({QUrl::fromLocalFile(outFile)});
  Q_EMIT toastMessage(QStringLiteral("Saved %1").arg(QFileInfo(outFile).fileName()), false);
  return outFile;
}

bool ActionEngine::lanShareActive() const {
  return m_lanServer && m_lanServer->isActive();
}

QString ActionEngine::lanShareUrl() const {
  return m_lanServer ? m_lanServer->shareUrl() : QString();
}

quint16 ActionEngine::lanSharePort() const {
  return m_lanServer ? m_lanServer->serverPort() : 0;
}

QString ActionEngine::lanShareToken() const {
  return m_lanServer ? m_lanServer->token() : QString();
}

bool ActionEngine::startLanShare() {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("Shelf is empty"), true);
    return false;
  }

  const QStringList paths = m_model->materializeEffectiveToLocalPaths();
  if (paths.isEmpty() || !m_lanServer->start(paths)) {
    Q_EMIT toastMessage(QStringLiteral("Could not start LAN share server"), true);
    return false;
  }

  m_lanShareQrDataUrl = QrCode::renderToDataUrl(m_lanServer->shareUrl(), 6, 4);
  Q_EMIT lanShareChanged();
  Q_EMIT toastMessage(QStringLiteral("LAN share started"), false);
  return true;
}

void ActionEngine::stopLanShare() {
  m_lanShareQrDataUrl.clear();
  if (m_lanServer) {
    m_lanServer->stop();
  }
  Q_EMIT lanShareChanged();
}

void ActionEngine::copyLanShareUrl() {
  const QString url = lanShareUrl();
  if (url.isEmpty()) {
    return;
  }
  writeClipboardText(url);
  Q_EMIT toastMessage(QStringLiteral("Copied LAN share URL"), false);
}

QVariantMap ActionEngine::buildPreview(int index) {
  QVariantMap out;
  if (!m_model || index < 0 || index >= m_model->count()) {
    return out;
  }

  const ShelfItem &item = m_model->items().at(index);
  out.insert(QStringLiteral("title"), item.name);
  out.insert(QStringLiteral("iconName"), item.iconName);
  out.insert(QStringLiteral("detail"), !item.localPath.isEmpty() ? item.localPath : item.url.toString());

  if (item.kind == QStringLiteral("text")) {
    out.insert(QStringLiteral("mode"), QStringLiteral("text"));
    out.insert(QStringLiteral("textContent"), item.rawText);
    out.insert(QStringLiteral("subtitle"),
               QStringLiteral("TEXT • %1").arg(ShelfModel::formatByteSize(item.sizeBytes)));
    return out;
  }

  if (item.kind == QStringLiteral("image") && !item.localPath.isEmpty()) {
    QImageReader reader(item.localPath);
    reader.setAutoTransform(true);
    const QSize dims = reader.size();
    const QString dimStr = dims.isValid()
                             ? QStringLiteral("%1 × %2 • ").arg(dims.width()).arg(dims.height())
                             : QString();
    out.insert(QStringLiteral("mode"), QStringLiteral("image"));
    out.insert(QStringLiteral("imageSource"), QUrl::fromLocalFile(item.localPath).toString());
    out.insert(QStringLiteral("subtitle"), QString(dimStr + ShelfModel::formatByteSize(item.sizeBytes)));
    return out;
  }

  if (!item.localPath.isEmpty()) {
    const QFileInfo fi(item.localPath);
    if (fi.isDir()) {
      const int entries = QDir(item.localPath).entryList(QDir::NoDotAndDotDot | QDir::AllEntries).size();
      out.insert(QStringLiteral("mode"), QStringLiteral("meta"));
      out.insert(QStringLiteral("subtitle"), QStringLiteral("FOLDER • %1 entries").arg(entries));
      return out;
    }

    const QString suffix = fi.suffix().toLower();
    if (item.mimeType == QStringLiteral("application/pdf") || suffix == QStringLiteral("pdf")) {
      const QString pdftoppm = QStandardPaths::findExecutable(QStringLiteral("pdftoppm"));
      if (!pdftoppm.isEmpty()) {
        const QString tempDir = m_model->ensureTempDir();
        const QString prefix = QDir(tempDir).filePath(QStringLiteral("pdf-preview-%1").arg(item.id));
        const QString expectedPng = prefix + QStringLiteral(".png");
        if (!QFileInfo::exists(expectedPng)) {
          QProcess proc;
          proc.start(pdftoppm, {
            QStringLiteral("-png"),
            QStringLiteral("-f"), QStringLiteral("1"),
            QStringLiteral("-l"), QStringLiteral("1"),
            QStringLiteral("-singlefile"),
            QStringLiteral("-scale-to"), QStringLiteral("900"),
            item.localPath,
            prefix
          });
          proc.waitForFinished(3000);
        }
        if (QFileInfo::exists(expectedPng)) {
          out.insert(QStringLiteral("mode"), QStringLiteral("image"));
          out.insert(QStringLiteral("imageSource"), QUrl::fromLocalFile(expectedPng).toString());
          out.insert(QStringLiteral("subtitle"),
                     QStringLiteral("PDF (Page 1) • %1").arg(ShelfModel::formatByteSize(item.sizeBytes)));
          return out;
        }
      }
      out.insert(QStringLiteral("mode"), QStringLiteral("meta"));
      out.insert(QStringLiteral("subtitle"),
                 QStringLiteral("PDF • %1 (install poppler for inline preview)").arg(ShelfModel::formatByteSize(item.sizeBytes)));
      return out;
    }

    const bool isTextFile = item.mimeType.startsWith(QStringLiteral("text/"))
                            || item.mimeType == QStringLiteral("application/json")
                            || item.mimeType == QStringLiteral("application/xml")
                            || item.mimeType == QStringLiteral("application/javascript")
                            || suffix == QStringLiteral("md") || suffix == QStringLiteral("txt")
                            || suffix == QStringLiteral("json") || suffix == QStringLiteral("yaml")
                            || suffix == QStringLiteral("yml") || suffix == QStringLiteral("toml")
                            || suffix == QStringLiteral("csv") || suffix == QStringLiteral("log")
                            || suffix == QStringLiteral("sh") || suffix == QStringLiteral("py")
                            || suffix == QStringLiteral("cpp") || suffix == QStringLiteral("h")
                            || suffix == QStringLiteral("qml") || suffix == QStringLiteral("cmake");

    if (isTextFile) {
      QFile file(item.localPath);
      if (file.open(QIODevice::ReadOnly)) {
        constexpr qint64 kMaxPreviewBytes = 65536;
        const QByteArray bytes = file.read(kMaxPreviewBytes + 1);
        const bool truncated = bytes.size() > kMaxPreviewBytes;
        QString text = QString::fromUtf8(truncated ? bytes.left(kMaxPreviewBytes) : bytes);
        if (truncated) {
          text += QStringLiteral("\n\n… (truncated at 64 KiB)");
        }
        out.insert(QStringLiteral("mode"), QStringLiteral("text"));
        out.insert(QStringLiteral("textContent"), text);
        out.insert(QStringLiteral("subtitle"),
                   QStringLiteral("%1 • %2").arg(item.mimeType, ShelfModel::formatByteSize(item.sizeBytes)));
        return out;
      }
    }
  }

  out.insert(QStringLiteral("mode"), QStringLiteral("meta"));
  out.insert(QStringLiteral("subtitle"),
             QStringLiteral("%1 • %2").arg(item.kind.toUpper(), ShelfModel::formatByteSize(item.sizeBytes)));
  return out;
}
