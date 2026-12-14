#include "UpdateChecker.h"

#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QVersionNumber>

namespace {

constexpr auto kLatestReleaseApiUrl = "https://api.github.com/repos/jacostag/KDropShelf/releases/latest";
constexpr auto kFallbackReleasePageUrl = "https://github.com/jacostag/KDropShelf/releases/latest";
constexpr auto kAllowedReleaseUrlPrefix = "https://github.com/jacostag/KDropShelf/";
constexpr int kDefaultDismissMs = 5000;
constexpr int kRequestTimeoutMs = 10000;

} // namespace

UpdateChecker::UpdateChecker(const QString &currentVersion, QObject *parent)
  : QObject(parent)
  , m_currentVersion(normalizeVersion(currentVersion))
{
  m_dismissTimer.setSingleShot(true);
  m_dismissTimer.setInterval(kDefaultDismissMs);
  connect(&m_dismissTimer, &QTimer::timeout, this, &UpdateChecker::dismissStatus);
}

void UpdateChecker::setDismissDelayMs(int ms) {
  m_dismissTimer.setInterval(qMax(1, ms));
}

QString UpdateChecker::normalizeVersion(const QString &raw) {
  QString cleaned = raw.trimmed();
  if (cleaned.startsWith(QLatin1Char('v')) || cleaned.startsWith(QLatin1Char('V'))) {
    cleaned.remove(0, 1);
  }
  return cleaned;
}

bool UpdateChecker::isNewerVersion(const QString &current, const QString &candidate) {
  const QString curClean = normalizeVersion(current);
  const QString candClean = normalizeVersion(candidate);
  if (curClean.isEmpty() || candClean.isEmpty()) {
    return false;
  }

  qsizetype curSuffixIdx = 0;
  qsizetype candSuffixIdx = 0;
  const QVersionNumber curVer = QVersionNumber::fromString(curClean, &curSuffixIdx);
  const QVersionNumber candVer = QVersionNumber::fromString(candClean, &candSuffixIdx);
  if (curVer.isNull() || candVer.isNull()) {
    return false;
  }

  return QVersionNumber::compare(candVer, curVer) > 0;
}

UpdateChecker::ParsedRelease UpdateChecker::parseReleasePayload(const QByteArray &payload) {
  ParsedRelease result;
  const QJsonDocument doc = QJsonDocument::fromJson(payload);
  if (!doc.isObject()) {
    return result;
  }

  const QJsonObject obj = doc.object();
  const QString tag = normalizeVersion(obj.value(QStringLiteral("tag_name")).toString());
  if (tag.isEmpty()) {
    return result;
  }

  QString htmlUrl = obj.value(QStringLiteral("html_url")).toString().trimmed();
  if (!htmlUrl.startsWith(QLatin1String(kAllowedReleaseUrlPrefix))) {
    htmlUrl = QString::fromLatin1(kFallbackReleasePageUrl);
  }

  result.valid = true;
  result.version = tag;
  result.htmlUrl = htmlUrl;
  return result;
}

void UpdateChecker::checkNow() {
  if (m_checking) {
    return;
  }

  m_dismissTimer.stop();
  m_checking = true;
  m_statusMessage = QStringLiteral("Checking for updates…");
  m_statusKind = QStringLiteral("info");
  Q_EMIT stateChanged();

  auto *nam = new QNetworkAccessManager(this);
  QNetworkRequest request{QUrl(QString::fromLatin1(kLatestReleaseApiUrl))};
  request.setTransferTimeout(kRequestTimeoutMs);
  request.setRawHeader("Accept", "application/vnd.github+json");
  request.setRawHeader(
    "User-Agent",
    QByteArray("KDropShelf/") + m_currentVersion.toUtf8()
  );

  QNetworkReply *reply = nam->get(request);
  connect(reply, &QNetworkReply::finished, this, [this, nam, reply]() {
    m_checking = false;
    const QNetworkReply::NetworkError netErr = reply->error();
    const QString errStr = reply->errorString();
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    reply->deleteLater();
    nam->deleteLater();

    if (netErr != QNetworkReply::NoError) {
      if (httpStatus == 403) {
        applyError(QStringLiteral("GitHub rate limit reached. Try again later."));
      } else {
        applyError(errStr);
      }
      return;
    }

    applyReleasePayload(body);
  });
}

void UpdateChecker::applyReleasePayload(const QByteArray &payload) {
  const ParsedRelease parsed = parseReleasePayload(payload);
  if (!parsed.valid) {
    applyError(QStringLiteral("Invalid response from GitHub."));
    return;
  }

  m_latestVersion = parsed.version;
  m_latestReleaseUrl = parsed.htmlUrl;
  m_updateAvailable = isNewerVersion(m_currentVersion, parsed.version);

  if (m_updateAvailable) {
    setStatus(
      QStringLiteral("Update available: v%1 (you have v%2)").arg(m_latestVersion, m_currentVersion),
      QStringLiteral("info"),
      false
    );
  } else {
    setStatus(
      QStringLiteral("KDropShelf v%1 is up to date.").arg(m_currentVersion),
      QStringLiteral("positive"),
      true
    );
  }
}

void UpdateChecker::applyError(const QString &errorDetail) {
  const QString detail = errorDetail.trimmed();
  const QString msg = detail.isEmpty()
                        ? QStringLiteral("Could not check for updates.")
                        : QStringLiteral("Could not check for updates: %1").arg(detail);
  setStatus(msg, QStringLiteral("error"), true);
}

void UpdateChecker::setStatus(const QString &message, const QString &kind, bool autoDismiss) {
  m_dismissTimer.stop();
  m_statusMessage = message;
  m_statusKind = kind;
  if (autoDismiss && !m_statusMessage.isEmpty()) {
    m_dismissTimer.start();
  }
  Q_EMIT stateChanged();
}

void UpdateChecker::openLatestRelease() const {
  const QString target = m_latestReleaseUrl.startsWith(QLatin1String(kAllowedReleaseUrlPrefix))
                           ? m_latestReleaseUrl
                           : QString::fromLatin1(kFallbackReleasePageUrl);
  QDesktopServices::openUrl(QUrl(target));
}

void UpdateChecker::dismissStatus() {
  m_dismissTimer.stop();
  if (m_statusMessage.isEmpty() && m_statusKind.isEmpty()) {
    return;
  }
  m_statusMessage.clear();
  m_statusKind.clear();
  Q_EMIT stateChanged();
}

void UpdateChecker::reset() {
  m_dismissTimer.stop();
  if (!m_updateAvailable && m_latestVersion.isEmpty() && m_latestReleaseUrl.isEmpty()
      && m_statusMessage.isEmpty() && m_statusKind.isEmpty()) {
    return;
  }
  m_updateAvailable = false;
  m_latestVersion.clear();
  m_latestReleaseUrl.clear();
  m_statusMessage.clear();
  m_statusKind.clear();
  Q_EMIT stateChanged();
}
