#include "ActionEngine.h"

#include "AppSettings.h"
#include "ShelfModel.h"

#include <KSystemClipboard>

#include <QClipboard>
#include <QCryptographicHash>
#include <QGuiApplication>
#include <QImage>
#include <QMimeData>
#include <QTimer>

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
