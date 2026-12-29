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

namespace {

struct ClipboardPayload {
  QList<QUrl> urls;
  QImage image;
  QString text;

  bool isEmpty() const {
    return urls.isEmpty() && image.isNull() && text.trimmed().isEmpty();
  }
};

QList<QUrl> parseUriListBytes(const QByteArray &raw, bool skipFirstLine) {
  QList<QUrl> urls;
  const QString decoded = QString::fromUtf8(raw);
  const QStringList lines = decoded.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  const int startIdx = skipFirstLine ? 1 : 0;
  for (int i = startIdx; i < lines.size(); ++i) {
    const QString trimmed = lines.at(i).trimmed();
    if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#'))) {
      continue;
    }
    const QUrl url = QUrl::fromEncoded(trimmed.toUtf8());
    if (url.isValid() && !url.scheme().isEmpty()) {
      urls.push_back(url);
    }
  }
  return urls;
}

ClipboardPayload extractClipboardPayload(const QMimeData *mime) {
  ClipboardPayload payload;
  if (!mime) {
    return payload;
  }

  // 1. Files / URIs first so copied files stage as local file items instead of plain paths
  if (mime->hasUrls() && !mime->urls().isEmpty()) {
    payload.urls = mime->urls();
  } else if (mime->hasFormat(QStringLiteral("text/uri-list"))) {
    payload.urls = parseUriListBytes(mime->data(QStringLiteral("text/uri-list")), false);
  } else if (mime->hasFormat(QStringLiteral("x-special/gnome-copied-files"))) {
    payload.urls = parseUriListBytes(mime->data(QStringLiteral("x-special/gnome-copied-files")), true);
  }

  if (!payload.urls.isEmpty()) {
    return payload;
  }

  // 2. Raw images (screenshots, browser "Copy Image", Wayland data-control image/* offers)
  if (mime->hasImage()) {
    payload.image = qvariant_cast<QImage>(mime->imageData());
  }
  if (payload.image.isNull()) {
    static const QStringList kPreferredImageFormats = {
      QStringLiteral("image/png"),
      QStringLiteral("image/jpeg"),
      QStringLiteral("image/webp"),
      QStringLiteral("image/bmp"),
      QStringLiteral("image/tiff"),
    };
    for (const QString &fmt : kPreferredImageFormats) {
      if (mime->hasFormat(fmt)) {
        const QImage img = QImage::fromData(mime->data(fmt));
        if (!img.isNull()) {
          payload.image = img;
          break;
        }
      }
    }
  }
  if (payload.image.isNull()) {
    for (const QString &fmt : mime->formats()) {
      if (fmt.startsWith(QStringLiteral("image/")) && fmt != QStringLiteral("image/svg+xml")) {
        const QImage img = QImage::fromData(mime->data(fmt));
        if (!img.isNull()) {
          payload.image = img;
          break;
        }
      }
    }
  }

  if (!payload.image.isNull()) {
    return payload;
  }

  // 3. Plain text / URL strings
  if (mime->hasText()) {
    payload.text = mime->text();
  }
  if (payload.text.trimmed().isEmpty()) {
    static const QStringList kTextFormats = {
      QStringLiteral("text/plain;charset=utf-8"),
      QStringLiteral("text/plain"),
      QStringLiteral("UTF8_STRING"),
    };
    for (const QString &fmt : kTextFormats) {
      if (mime->hasFormat(fmt)) {
        const QString decoded = QString::fromUtf8(mime->data(fmt));
        if (!decoded.trimmed().isEmpty()) {
          payload.text = decoded;
          break;
        }
      }
    }
  }

  return payload;
}

QString payloadSignature(const ClipboardPayload &payload) {
  if (!payload.urls.isEmpty()) {
    QStringList parts;
    parts.reserve(payload.urls.size());
    for (const QUrl &u : payload.urls) {
      parts.push_back(u.toString());
    }
    return QStringLiteral("urls:") + parts.join(QLatin1Char('\n'));
  }
  if (!payload.image.isNull()) {
    const QImage rgba = payload.image.convertToFormat(QImage::Format_RGBA8888);
    const QByteArray bytes(reinterpret_cast<const char *>(rgba.constBits()),
                           static_cast<qsizetype>(rgba.sizeInBytes()));
    return QStringLiteral("img:%1x%2:%3")
      .arg(payload.image.width())
      .arg(payload.image.height())
      .arg(QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()));
  }
  if (!payload.text.trimmed().isEmpty()) {
    return QStringLiteral("txt:") + QString::fromLatin1(
      QCryptographicHash::hash(payload.text.toUtf8(), QCryptographicHash::Sha256).toHex()
    );
  }
  return {};
}

const QMimeData *currentClipboardMimeData() {
  if (KSystemClipboard *sysCb = KSystemClipboard::instance()) {
    if (const QMimeData *mime = sysCb->mimeData(QClipboard::Clipboard)) {
      if (!mime->formats().isEmpty() || mime->hasUrls() || mime->hasImage() || mime->hasText()) {
        return mime;
      }
    }
  }
  if (QClipboard *cb = QGuiApplication::clipboard()) {
    return cb->mimeData(QClipboard::Clipboard);
  }
  return nullptr;
}

} // namespace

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

void ActionEngine::writeClipboardText(const QString &text) {
  const QString sig = QStringLiteral("txt:") + QString::fromLatin1(
    QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex()
  );
  m_lastInternalClipboardWriteMs = QDateTime::currentMSecsSinceEpoch();
  m_suppressedClipboardKey = sig;

  if (KSystemClipboard *sysCb = KSystemClipboard::instance()) {
    auto *mime = new QMimeData();
    mime->setText(text);
    sysCb->setMimeData(mime, QClipboard::Clipboard);
  } else if (QClipboard *cb = QGuiApplication::clipboard()) {
    cb->setText(text);
  }

  m_lastInternalClipboardWriteMs = QDateTime::currentMSecsSinceEpoch();
  m_suppressedClipboardKey = sig;
}

void ActionEngine::syncObservedClipboardKey() {
  m_suppressedClipboardKey = payloadSignature(extractClipboardPayload(currentClipboardMimeData()));
}

int ActionEngine::stageClipboardFromWatch() {
  if (!m_model || isRecentInternalClipboardWrite()) {
    return 0;
  }

  const ClipboardPayload payload = extractClipboardPayload(currentClipboardMimeData());
  const QString sig = payloadSignature(payload);
  if (sig.isEmpty()) {
    return 0;
  }
  if (!m_suppressedClipboardKey.isEmpty() && sig == m_suppressedClipboardKey) {
    return 0;
  }

  m_suppressedClipboardKey.clear();

  int added = 0;
  if (!payload.urls.isEmpty()) {
    added += m_model->addUrls(payload.urls);
  } else if (!payload.image.isNull()) {
    if (m_model->addImage(payload.image)) {
      added += 1;
    }
  } else if (!payload.text.trimmed().isEmpty()) {
    if (m_model->addText(payload.text)) {
      added += 1;
    }
  }

  if (added > 0) {
    Q_EMIT toastMessage(QStringLiteral("Pasted %1 item(s)").arg(added), false);
  }
  return added;
}

bool ActionEngine::isRecentInternalClipboardWrite() const {
  if (m_lastInternalClipboardWriteMs <= 0) {
    return false;
  }
  return (QDateTime::currentMSecsSinceEpoch() - m_lastInternalClipboardWriteMs) < 800;
}

void ActionEngine::copyPaths() {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("Nothing to copy"), true);
    return;
  }

  const QVector<int> targetIndices = m_model->effectiveTargetIndices();
  QVector<ShelfItem> targetItems;
  targetItems.reserve(targetIndices.size());
  for (int idx : targetIndices) {
    targetItems.push_back(m_model->items().at(idx));
  }

  const QString format = m_settings ? m_settings->pathCopyFormat() : QStringLiteral("newline");
  const QString formatted = formatPaths(targetItems, format);
  if (formatted.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No paths available"), true);
    return;
  }

  writeClipboardText(formatted);
  Q_EMIT toastMessage(
    QStringLiteral("Copied %1 path(s)").arg(targetItems.size()),
    false
  );
}

void ActionEngine::copyItem(int index) {
  if (!m_model || index < 0 || index >= m_model->count()) {
    return;
  }

  const ShelfItem &item = m_model->items().at(index);
  QString text;
  if (item.kind == QStringLiteral("text") && !item.rawText.isEmpty()) {
    text = item.rawText;
  } else {
    const QString format = m_settings ? m_settings->pathCopyFormat() : QStringLiteral("newline");
    text = formatPaths({item}, format);
  }

  if (text.isEmpty()) {
    return;
  }

  writeClipboardText(text);
  Q_EMIT toastMessage(
    item.kind == QStringLiteral("text")
      ? QStringLiteral("Copied text to clipboard")
      : QStringLiteral("Copied %1").arg(item.name),
    false
  );
}

int ActionEngine::pasteClipboard(bool silent) {
  if (!m_model) {
    return 0;
  }

  const ClipboardPayload payload = extractClipboardPayload(currentClipboardMimeData());
  if (payload.isEmpty()) {
    if (!silent) {
      Q_EMIT toastMessage(QStringLiteral("Clipboard is empty"), true);
    }
    return 0;
  }

  int added = 0;
  if (!payload.urls.isEmpty()) {
    added += m_model->addUrls(payload.urls);
  } else if (!payload.image.isNull()) {
    if (m_model->addImage(payload.image)) {
      added += 1;
    }
  } else if (!payload.text.trimmed().isEmpty()) {
    if (m_model->addText(payload.text)) {
      added += 1;
    }
  }

  if (added > 0) {
    m_suppressedClipboardKey.clear();
    Q_EMIT toastMessage(QStringLiteral("Pasted %1 item(s)").arg(added), false);
  } else if (!silent) {
    Q_EMIT toastMessage(QStringLiteral("Already on shelf"), false);
  }
  return added;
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

bool ActionEngine::webpSupported() const {
  return QImageWriter::supportedImageFormats().contains(QByteArrayLiteral("webp"));
}

int ActionEngine::processImages(const QString &operation, int targetIndex) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("No images on shelf"), true);
    return 0;
  }

  const QString op = operation.toLower();
  if (op == QStringLiteral("webp") && !webpSupported()) {
    Q_EMIT toastMessage(QStringLiteral("WebP format plugin not installed"), true);
    return 0;
  }

  QVector<int> indices;
  if (targetIndex >= 0 && targetIndex < m_model->count()) {
    if (m_model->items().at(targetIndex).kind == QStringLiteral("image")) {
      indices.push_back(targetIndex);
    }
  } else {
    for (int i : m_model->effectiveTargetIndices()) {
      if (m_model->items().at(i).kind == QStringLiteral("image")) {
        indices.push_back(i);
      }
    }
  }

  if (indices.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No images to process"), true);
    return 0;
  }

  const QString tempDir = m_model->ensureTempDir();
  int processed = 0;
  qint64 bytesBefore = 0;
  qint64 bytesAfter = 0;

  for (int idx : indices) {
    const ShelfItem &item = m_model->items().at(idx);
    if (item.localPath.isEmpty()) {
      continue;
    }

    QImageReader reader(item.localPath);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull()) {
      continue;
    }

    bytesBefore += item.sizeBytes;

    QFileInfo srcInfo(item.localPath);
    const QString baseName = srcInfo.completeBaseName().isEmpty()
                               ? QStringLiteral("image")
                               : srcInfo.completeBaseName();

    QByteArray outFormat;
    QString outExt;
    QString tag;
    int quality = -1;

    if (op == QStringLiteral("png")) {
      outFormat = QByteArrayLiteral("PNG");
      outExt = QStringLiteral("png");
    } else if (op == QStringLiteral("jpeg") || op == QStringLiteral("jpg")) {
      outFormat = QByteArrayLiteral("JPEG");
      outExt = QStringLiteral("jpg");
      quality = 88;
    } else if (op == QStringLiteral("webp")) {
      outFormat = QByteArrayLiteral("WEBP");
      outExt = QStringLiteral("webp");
      quality = 86;
    } else if (op == QStringLiteral("shrink")) {
      constexpr int kMaxDim = 1600;
      if (img.width() > kMaxDim || img.height() > kMaxDim) {
        img = img.scaled(kMaxDim, kMaxDim, Qt::KeepAspectRatio, Qt::SmoothTransformation);
      }
      tag = QStringLiteral("-shrunk");
      if (img.hasAlphaChannel()) {
        outFormat = QByteArrayLiteral("PNG");
        outExt = QStringLiteral("png");
      } else {
        outFormat = QByteArrayLiteral("JPEG");
        outExt = QStringLiteral("jpg");
        quality = 82;
      }
    } else if (op == QStringLiteral("strip-exif")) {
      tag = QStringLiteral("-clean");
      const QString srcSuffix = srcInfo.suffix().toLower();
      if (srcSuffix == QStringLiteral("jpg") || srcSuffix == QStringLiteral("jpeg")) {
        outFormat = QByteArrayLiteral("JPEG");
        outExt = QStringLiteral("jpg");
        quality = 92;
      } else if (srcSuffix == QStringLiteral("webp") && webpSupported()) {
        outFormat = QByteArrayLiteral("WEBP");
        outExt = QStringLiteral("webp");
        quality = 90;
      } else {
        outFormat = QByteArrayLiteral("PNG");
        outExt = QStringLiteral("png");
      }
    } else {
      continue;
    }

    if (outFormat == QByteArrayLiteral("JPEG") && img.hasAlphaChannel()) {
      QImage flat(img.size(), QImage::Format_RGB32);
      flat.fill(Qt::white);
      QPainter painter(&flat);
      painter.drawImage(0, 0, img);
      painter.end();
      img = flat;
    }

    QString outPath = QDir(tempDir).filePath(QStringLiteral("%1%2.%3").arg(baseName, tag, outExt));
    int suffix = 1;
    while (QFileInfo::exists(outPath)) {
      outPath = QDir(tempDir).filePath(
        QStringLiteral("%1%2-%3.%4").arg(baseName, tag).arg(suffix++).arg(outExt)
      );
    }

    QImageWriter writer(outPath, outFormat);
    if (quality >= 0) {
      writer.setQuality(quality);
    }
    if (!writer.write(img)) {
      continue;
    }

    bytesAfter += QFileInfo(outPath).size();
    if (m_model->replaceItemWithTempFile(idx, outPath)) {
      ++processed;
    }
  }

  if (processed == 0) {
    Q_EMIT toastMessage(QStringLiteral("Image processing failed"), true);
    return 0;
  }

  if (op == QStringLiteral("shrink")) {
    Q_EMIT toastMessage(
      QStringLiteral("Shrunk %1 image(s): %2 → %3")
        .arg(processed)
        .arg(ShelfModel::formatByteSize(bytesBefore), ShelfModel::formatByteSize(bytesAfter)),
      false
    );
  } else if (op == QStringLiteral("strip-exif")) {
    Q_EMIT toastMessage(QStringLiteral("Stripped EXIF from %1 image(s)").arg(processed), false);
  } else {
    Q_EMIT toastMessage(
      QStringLiteral("Converted %1 image(s) to %2").arg(processed).arg(op.toUpper()),
      false
    );
  }
  return processed;
}

QString ActionEngine::combineImagesToPdf(int targetIndex) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("No images on shelf"), true);
    return {};
  }

  QVector<int> indices;
  if (targetIndex >= 0 && targetIndex < m_model->count()) {
    if (m_model->items().at(targetIndex).kind == QStringLiteral("image")) {
      indices.push_back(targetIndex);
    }
  } else {
    for (int i : m_model->effectiveTargetIndices()) {
      if (m_model->items().at(i).kind == QStringLiteral("image")) {
        indices.push_back(i);
      }
    }
  }

  if (indices.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No images to export as PDF"), true);
    return {};
  }

  QVector<QImage> images;
  QVector<int> validIndices;
  images.reserve(indices.size());
  validIndices.reserve(indices.size());
  for (int idx : indices) {
    const ShelfItem &item = m_model->items().at(idx);
    if (item.localPath.isEmpty()) {
      continue;
    }
    QImageReader reader(item.localPath);
    reader.setAutoTransform(true);
    const QImage img = reader.read();
    if (!img.isNull()) {
      images.push_back(img);
      validIndices.push_back(idx);
    }
  }

  if (images.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("Failed to read staged image(s)"), true);
    return {};
  }

  const QString tempDir = m_model->ensureTempDir();
  QString baseName;
  if (validIndices.size() == 1) {
    const QFileInfo srcInfo(m_model->items().at(validIndices.first()).localPath);
    baseName = srcInfo.completeBaseName().isEmpty()
                 ? QStringLiteral("image")
                 : srcInfo.completeBaseName();
  } else {
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    baseName = QStringLiteral("images-%1").arg(stamp);
  }

  QString outPath = QDir(tempDir).filePath(QStringLiteral("%1.pdf").arg(baseName));
  int suffix = 1;
  while (QFileInfo::exists(outPath)) {
    outPath = QDir(tempDir).filePath(QStringLiteral("%1-%2.pdf").arg(baseName).arg(suffix++));
  }

  {
    QPdfWriter writer(outPath);
    writer.setCreator(QStringLiteral("KDropShelf"));
    writer.setTitle(baseName);
    writer.setResolution(150);

    const auto layoutForImage = [](const QImage &img) {
      const auto orientation = img.width() > img.height()
                                 ? QPageLayout::Landscape
                                 : QPageLayout::Portrait;
      return QPageLayout(QPageSize(QPageSize::Letter),
                         orientation,
                         QMarginsF(12.0, 12.0, 12.0, 12.0),
                         QPageLayout::Millimeter);
    };

    writer.setPageLayout(layoutForImage(images.first()));

    QPainter painter;
    if (!painter.begin(&writer)) {
      Q_EMIT toastMessage(QStringLiteral("Failed to create PDF file"), true);
      return {};
    }
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    for (int i = 0; i < images.size(); ++i) {
      if (i > 0) {
        writer.setPageLayout(layoutForImage(images.at(i)));
        writer.newPage();
      }

      const QRect pageRect = painter.viewport();
      const QSize scaled = images.at(i).size().scaled(pageRect.size(), Qt::KeepAspectRatio);
      const QRect targetRect(
        pageRect.x() + (pageRect.width() - scaled.width()) / 2,
        pageRect.y() + (pageRect.height() - scaled.height()) / 2,
        scaled.width(),
        scaled.height()
      );
      painter.drawImage(targetRect, images.at(i));
    }

    painter.end();
  }

  if (!QFileInfo::exists(outPath) || QFileInfo(outPath).size() <= 0) {
    Q_EMIT toastMessage(QStringLiteral("Failed to write PDF file"), true);
    return {};
  }

  // Replace the first combined image with the PDF, then remove remaining combined images in reverse order.
  if (!m_model->replaceItemWithTempFile(validIndices.first(), outPath)) {
    Q_EMIT toastMessage(QStringLiteral("Failed to stage generated PDF"), true);
    return {};
  }
  for (int i = validIndices.size() - 1; i >= 1; --i) {
    m_model->removeAt(validIndices.at(i));
  }

  Q_EMIT toastMessage(
    QStringLiteral("Created %1 (%2 page%3)")
      .arg(QFileInfo(outPath).fileName())
      .arg(images.size())
      .arg(images.size() == 1 ? QString() : QStringLiteral("s")),
    false
  );
  return outPath;
}

QString ActionEngine::computeRenamedFileName(const QString &originalFileName,
                                             const QString &prefix,
                                             const QString &suffix,
                                             bool sequential,
                                             int seqIndex,
                                             int seqWidth,
                                             bool normalize) {
  const QFileInfo fi(originalFileName);
  QString base = fi.completeBaseName();
  QString ext = fi.suffix();

  if (normalize) {
    base = base.toLower();
    base.replace(QRegularExpression(QStringLiteral("[^a-z0-9._-]+")), QStringLiteral("-"));
    base.replace(QRegularExpression(QStringLiteral("-{2,}")), QStringLiteral("-"));
    base.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    ext = ext.toLower();
  }

  QString cleanPrefix = prefix.trimmed();
  QString cleanSuffix = suffix.trimmed();
  cleanPrefix.remove(QLatin1Char('/'));
  cleanSuffix.remove(QLatin1Char('/'));

  QString outBase;
  if (sequential) {
    const QString num = QString::number(seqIndex).rightJustified(seqWidth, QLatin1Char('0'));
    if (!cleanPrefix.isEmpty()) {
      outBase = cleanPrefix + QLatin1Char('-') + num + cleanSuffix;
    } else {
      outBase = (base.isEmpty() ? QStringLiteral("item") : base) + QLatin1Char('-') + num + cleanSuffix;
    }
  } else {
    outBase = cleanPrefix + (base.isEmpty() ? QStringLiteral("item") : base) + cleanSuffix;
  }

  if (outBase.isEmpty()) {
    outBase = QStringLiteral("item");
  }
  return ext.isEmpty() ? outBase : (outBase + QLatin1Char('.') + ext);
}

QString ActionEngine::previewBatchRename(const QString &prefix,
                                         const QString &suffix,
                                         bool sequential,
                                         bool normalize) const {
  if (!m_model || m_model->count() == 0) {
    return {};
  }
  const int width = m_model->count() >= 100 ? 3 : 2;
  for (const ShelfItem &item : m_model->items()) {
    if (!item.localPath.isEmpty()) {
      const QString orig = QFileInfo(item.localPath).fileName();
      return QStringLiteral("%1 → %2").arg(
        orig,
        computeRenamedFileName(orig, prefix, suffix, sequential, 1, width, normalize)
      );
    }
  }
  return QStringLiteral("No local files to rename");
}

int ActionEngine::batchRename(const QString &prefix,
                              const QString &suffix,
                              bool sequential,
                              bool normalize) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("Shelf is empty"), true);
    return 0;
  }

  QVector<int> fileIndices;
  for (int i = 0; i < m_model->count(); ++i) {
    const ShelfItem &item = m_model->items().at(i);
    if (!item.localPath.isEmpty() && QFileInfo(item.localPath).isFile()) {
      fileIndices.push_back(i);
    }
  }
  if (fileIndices.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No files to rename"), true);
    return 0;
  }

  const QString tempDir = m_model->ensureTempDir();
  const int width = fileIndices.size() >= 100 ? 3 : 2;
  int renamed = 0;

  for (int pos = 0; pos < fileIndices.size(); ++pos) {
    const int idx = fileIndices.at(pos);
    const ShelfItem &item = m_model->items().at(idx);
    const QFileInfo srcInfo(item.localPath);
    const QString targetName = computeRenamedFileName(
      srcInfo.fileName(), prefix, suffix, sequential, pos + 1, width, normalize
    );

    QString outPath = QDir(tempDir).filePath(targetName);
    if (outPath == item.localPath) {
      continue;
    }
    int collision = 1;
    while (QFileInfo::exists(outPath)) {
      const QFileInfo tf(targetName);
      const QString disambig = tf.suffix().isEmpty()
                                 ? QStringLiteral("%1-%2").arg(tf.completeBaseName()).arg(collision++)
                                 : QStringLiteral("%1-%2.%3").arg(tf.completeBaseName()).arg(collision++).arg(tf.suffix());
      outPath = QDir(tempDir).filePath(disambig);
    }

    if (QFile::copy(item.localPath, outPath) && m_model->replaceItemWithTempFile(idx, outPath)) {
      ++renamed;
    }
  }

  if (renamed > 0) {
    Q_EMIT toastMessage(QStringLiteral("Renamed %1 file(s)").arg(renamed), false);
  } else {
    Q_EMIT toastMessage(QStringLiteral("No filenames changed"), false);
  }
  return renamed;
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

QString ActionEngine::expandCommandTemplate(const QString &cmdTemplate, const QStringList &quotedPaths) {
  if (quotedPaths.isEmpty()) {
    return cmdTemplate;
  }
  const QString allQuoted = quotedPaths.join(QLatin1Char(' '));
  const QString firstQuoted = quotedPaths.first();
  QString out;
  out.reserve(cmdTemplate.size() + allQuoted.size());
  for (qsizetype i = 0; i < cmdTemplate.size(); ++i) {
    if (cmdTemplate.at(i) == QLatin1Char('%') && i + 1 < cmdTemplate.size()) {
      const QChar next = cmdTemplate.at(i + 1);
      if (next == QLatin1Char('F')) {
        out.append(allQuoted);
        ++i;
        continue;
      }
      if (next == QLatin1Char('f')) {
        out.append(firstQuoted);
        ++i;
        continue;
      }
    }
    out.append(cmdTemplate.at(i));
  }
  return out;
}

bool ActionEngine::customActionMatchesShelf(const QString &actionId) const {
  if (!m_settings || !m_model) {
    return true;
  }
  const QVariantMap entry = m_settings->customActionById(actionId);
  if (entry.isEmpty()) {
    return false;
  }
  const QString pattern = entry.value(QStringLiteral("matchRegex")).toString().trimmed();
  if (pattern.isEmpty()) {
    return true;
  }
  const QRegularExpression re(pattern);
  if (!re.isValid()) {
    return false;
  }
  for (const ShelfItem &item : m_model->items()) {
    const QString target = item.name + QLatin1Char(' ') + item.mimeType + QLatin1Char(' ') + item.localPath;
    if (re.match(target).hasMatch()) {
      return true;
    }
  }
  return false;
}

QVariantMap ActionEngine::testCustomAction(const QString &matchRegex,
                                           const QString &command,
                                           const QString &samplePath) const {
  QVariantMap res;
  const QString trimmedSample = samplePath.trimmed();
  const QString trimmedRegex = matchRegex.trimmed();
  if (trimmedRegex.isEmpty()) {
    res.insert(QStringLiteral("regexValid"), true);
    res.insert(QStringLiteral("regexMatched"), true);
  } else {
    const QRegularExpression re(trimmedRegex);
    res.insert(QStringLiteral("regexValid"), re.isValid());
    res.insert(QStringLiteral("regexMatched"), re.isValid() && re.match(trimmedSample).hasMatch());
  }

  const QString cmdTemplate = command.trimmed();
  if (cmdTemplate.isEmpty()) {
    res.insert(QStringLiteral("ok"), false);
    res.insert(QStringLiteral("stdout"), QString());
    res.insert(QStringLiteral("stderr"), QStringLiteral("Command is empty"));
    return res;
  }

  const QStringList paths = trimmedSample.isEmpty() ? QStringList{} : QStringList{trimmedSample};
  QStringList quotedPaths;
  for (const QString &p : paths) {
    quotedPaths.push_back(shellQuote(p));
  }
  const QString expanded = expandCommandTemplate(cmdTemplate, quotedPaths);

  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("KDROPSHELF_FILE"), paths.isEmpty() ? QString() : paths.first());
  env.insert(QStringLiteral("KDROPSHELF_FILES"), paths.join(QLatin1Char('\n')));
  proc.setProcessEnvironment(env);
  proc.start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), expanded});
  if (!proc.waitForFinished(2000)) {
    proc.kill();
    res.insert(QStringLiteral("ok"), false);
    res.insert(QStringLiteral("stdout"), QString());
    res.insert(QStringLiteral("stderr"), QStringLiteral("Timed out after 2s"));
    return res;
  }
  const int code = proc.exitCode();
  const bool ok = (proc.exitStatus() == QProcess::NormalExit && code == 0);
  res.insert(QStringLiteral("ok"), ok);
  res.insert(QStringLiteral("exitCode"), code);
  res.insert(QStringLiteral("stdout"), QString::fromUtf8(proc.readAllStandardOutput()).trimmed());
  res.insert(QStringLiteral("stderr"), QString::fromUtf8(proc.readAllStandardError()).trimmed());
  return res;
}

void ActionEngine::runCustomActionById(const QString &actionId) {
  if (!m_settings) {
    return;
  }
  const QVariantMap entry = m_settings->customActionById(actionId);
  if (entry.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("Custom action not found"), true);
    return;
  }
  const QString name = entry.value(QStringLiteral("name")).toString().trimmed();
  const QString behavior = entry.value(QStringLiteral("outputBehavior")).toString();
  executeCustomCommand(
    name.isEmpty() ? QStringLiteral("Custom Action") : name,
    entry.value(QStringLiteral("command")).toString(),
    behavior.isEmpty() ? QStringLiteral("auto") : behavior
  );
}

void ActionEngine::executeCustomCommand(const QString &actionLabel,
                                        const QString &rawTemplate,
                                        const QString &outputBehavior) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("Shelf is empty"), true);
    return;
  }
  if (m_busy) {
    return;
  }

  const QString cmdTemplate = rawTemplate.trimmed();
  if (cmdTemplate.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("Configure a Custom Action command in Settings first"), true);
    return;
  }

  const QStringList paths = m_model->materializeEffectiveToLocalPaths();
  if (paths.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No files available for custom action"), true);
    return;
  }

  QStringList quotedPaths;
  quotedPaths.reserve(paths.size());
  for (const QString &p : paths) {
    quotedPaths.push_back(shellQuote(p));
  }

  const QString expanded = expandCommandTemplate(cmdTemplate, quotedPaths);
  const QString behavior = outputBehavior.trimmed().isEmpty()
    ? QStringLiteral("auto")
    : outputBehavior.trimmed().toLower();

  auto *proc = new QProcess(this);
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("KDROPSHELF_FILE"), paths.first());
  env.insert(QStringLiteral("KDROPSHELF_FILES"), paths.join(QLatin1Char('\n')));
  proc->setProcessEnvironment(env);
  setBusy(true);

  const QString label = actionLabel.trimmed().isEmpty() ? QStringLiteral("Custom Action") : actionLabel.trimmed();
  auto *timeout = new QTimer(proc);
  timeout->setSingleShot(true);
  connect(timeout, &QTimer::timeout, this, [this, proc, label]() {
    if (proc->state() != QProcess::NotRunning) {
      proc->setProperty("kdsTimedOut", true);
      proc->kill();
      setBusy(false);
      Q_EMIT toastMessage(QStringLiteral("%1 timed out after 30s").arg(label), true);
      Q_EMIT customActionFinished(false, QStringLiteral("Timed out after 30s"));
    }
  });

  connect(proc, &QProcess::finished, this,
          [this, proc, timeout, label, behavior](int exitCode, QProcess::ExitStatus exitStatus) {
            timeout->stop();
            const bool timedOut = proc->property("kdsTimedOut").toBool();
            const QString out = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
            const QString err = QString::fromUtf8(proc->readAllStandardError()).trimmed();
            proc->deleteLater();
            if (timedOut) {
              return;
            }
            setBusy(false);

            const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0);
            if (ok) {
              if (behavior == QStringLiteral("copy")) {
                if (!out.isEmpty()) {
                  writeClipboardText(out);
                  Q_EMIT toastMessage(QStringLiteral("%1: copied to clipboard").arg(label), false);
                } else {
                  Q_EMIT toastMessage(QStringLiteral("%1 completed").arg(label), false);
                }
              } else if (behavior == QStringLiteral("none")) {
                Q_EMIT toastMessage(QStringLiteral("%1 completed").arg(label), false);
              } else if (behavior == QStringLiteral("notify")) {
                Q_EMIT toastMessage(
                  out.isEmpty() ? QStringLiteral("%1 completed").arg(label) : out.left(80),
                  false
                );
              } else {
                if (out.startsWith(QStringLiteral("http://")) || out.startsWith(QStringLiteral("https://"))) {
                  writeClipboardText(out);
                  Q_EMIT toastMessage(QStringLiteral("%1: URL copied to clipboard").arg(label), false);
                } else {
                  Q_EMIT toastMessage(
                    out.isEmpty() ? QStringLiteral("%1 completed").arg(label) : out.left(80),
                    false
                  );
                }
              }
            } else {
              Q_EMIT toastMessage(
                err.isEmpty() ? QStringLiteral("%1 failed (exit %2)").arg(label).arg(exitCode) : err.left(80),
                true
              );
            }
            Q_EMIT customActionFinished(ok, ok ? out : err);
          });

  connect(proc, &QProcess::errorOccurred, this, [this, proc, timeout, label](QProcess::ProcessError err) {
    if (err == QProcess::FailedToStart) {
      timeout->stop();
      setBusy(false);
      proc->deleteLater();
      Q_EMIT toastMessage(QStringLiteral("Failed to launch %1").arg(label), true);
      Q_EMIT customActionFinished(false, QString());
    }
  });

  proc->start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), expanded});
  timeout->start(30000);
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
