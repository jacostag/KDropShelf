#include "LanShareServer.h"

#include "ShelfModel.h"

#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QMimeDatabase>
#include <QNetworkInterface>
#include <QTcpSocket>
#include <QUrl>
#include <QUuid>

namespace {

QString htmlEscape(const QString &in) {
  QString out = in;
  out.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
  out.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
  out.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
  out.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
  return out;
}

void writeSimpleResponse(QTcpSocket *socket, const QByteArray &status, const QByteArray &contentType, const QByteArray &body) {
  QByteArray header;
  header.append("HTTP/1.1 ");
  header.append(status);
  header.append("\r\nContent-Type: ");
  header.append(contentType);
  header.append("\r\nContent-Length: ");
  header.append(QByteArray::number(body.size()));
  header.append("\r\nConnection: close\r\n\r\n");
  socket->write(header);
  socket->write(body);
  socket->disconnectFromHost();
}

} // namespace

LanShareServer::LanShareServer(QObject *parent)
  : QObject(parent)
{
  connect(&m_server, &QTcpServer::newConnection, this, &LanShareServer::handleNewConnection);
}

LanShareServer::~LanShareServer() {
  stop();
}

bool LanShareServer::isActive() const {
  return m_server.isListening();
}

QString LanShareServer::detectLanIpv4() {
  const auto interfaces = QNetworkInterface::allInterfaces();
  for (const QNetworkInterface &iface : interfaces) {
    const auto flags = iface.flags();
    if (!flags.testFlag(QNetworkInterface::IsUp)
        || !flags.testFlag(QNetworkInterface::IsRunning)
        || flags.testFlag(QNetworkInterface::IsLoopBack)) {
      continue;
    }
    const auto entries = iface.addressEntries();
    for (const QNetworkAddressEntry &entry : entries) {
      const QHostAddress ip = entry.ip();
      if (ip.protocol() == QAbstractSocket::IPv4Protocol && !ip.isLoopback() && !ip.isLinkLocal()) {
        return ip.toString();
      }
    }
  }
  return QStringLiteral("127.0.0.1");
}

bool LanShareServer::start(const QStringList &filePaths) {
  stop();

  m_files.clear();
  for (const QString &p : filePaths) {
    if (QFileInfo::exists(p) && QFileInfo(p).isFile()) {
      m_files.push_back(p);
    }
  }
  if (m_files.isEmpty()) {
    return false;
  }

  if (!m_server.listen(QHostAddress::AnyIPv4, 0)) {
    return false;
  }

  m_token = QUuid::createUuid().toString(QUuid::Id128).left(8);
  const QString host = detectLanIpv4();
  m_shareUrl = QStringLiteral("http://%1:%2/s/%3/").arg(host).arg(m_server.serverPort()).arg(m_token);
  Q_EMIT activeChanged();
  return true;
}

void LanShareServer::stop() {
  const bool wasActive = m_server.isListening();
  if (wasActive) {
    m_server.close();
  }
  m_files.clear();
  m_token.clear();
  m_shareUrl.clear();
  if (wasActive) {
    Q_EMIT activeChanged();
  }
}

void LanShareServer::handleNewConnection() {
  while (QTcpSocket *socket = m_server.nextPendingConnection()) {
    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    auto buffer = std::make_shared<QByteArray>();
    connect(socket, &QTcpSocket::readyRead, this, [this, socket, buffer]() {
      buffer->append(socket->readAll());
      if (buffer->contains("\r\n\r\n") || buffer->size() > 8192) {
        handleRequest(socket, *buffer);
      }
    });
  }
}

void LanShareServer::handleRequest(QTcpSocket *socket, const QByteArray &requestData) {
  const int lineEnd = requestData.indexOf("\r\n");
  const QByteArray requestLine = (lineEnd > 0) ? requestData.left(lineEnd) : requestData;
  const QList<QByteArray> parts = requestLine.split(' ');
  if (parts.size() < 2 || (parts[0] != "GET" && parts[0] != "HEAD")) {
    writeSimpleResponse(socket, "405 Method Not Allowed", "text/plain; charset=utf-8", "Method Not Allowed");
    return;
  }

  const QString path = QUrl::fromPercentEncoding(parts[1]);
  const QString basePrefix = QStringLiteral("/s/%1").arg(m_token);
  if (path == basePrefix || path == basePrefix + QLatin1Char('/')) {
    QString html = QStringLiteral(
      "<!doctype html><html><head><meta charset='utf-8'>"
      "<meta name='viewport' content='width=device-width,initial-scale=1'>"
      "<title>KDropShelf Share</title>"
      "<style>body{font-family:system-ui,sans-serif;background:#1b1e20;color:#eff0f1;margin:0;padding:24px;}"
      "h1{font-size:20px;margin:0 0 16px;}ul{list-style:none;padding:0;margin:0;max-width:560px;}"
      "li{display:flex;justify-content:space-between;align-items:center;gap:12px;padding:12px 14px;"
      "margin-bottom:10px;background:#232629;border:1px solid #3daee944;border-radius:10px;}"
      ".meta{font-size:12px;color:#9ea4aa;}a{background:#3daee9;color:#111;text-decoration:none;"
      "padding:8px 14px;border-radius:8px;font-weight:600;white-space:nowrap;}</style></head><body>"
      "<h1>KDropShelf — Shared Files</h1><ul>"
    );
    for (int i = 0; i < m_files.size(); ++i) {
      const QFileInfo fi(m_files.at(i));
      html += QStringLiteral("<li><div><div>%1</div><div class='meta'>%2</div></div>"
                             "<a href='%3/file/%4'>Download</a></li>")
                .arg(htmlEscape(fi.fileName()),
                     ShelfModel::formatByteSize(fi.size()),
                     basePrefix)
                .arg(i);
    }
    html += QStringLiteral("</ul></body></html>");
    writeSimpleResponse(socket, "200 OK", "text/html; charset=utf-8", html.toUtf8());
    return;
  }

  const QString filePrefix = basePrefix + QStringLiteral("/file/");
  if (path.startsWith(filePrefix)) {
    bool ok = false;
    const int idx = path.mid(filePrefix.size()).toInt(&ok);
    if (ok && idx >= 0 && idx < m_files.size()) {
      const QString filePath = m_files.at(idx);
      QFile file(filePath);
      if (file.open(QIODevice::ReadOnly)) {
        const QFileInfo fi(filePath);
        QMimeDatabase mimeDb;
        const QByteArray mime = mimeDb.mimeTypeForFile(fi).name().toUtf8();
        QString safeName = fi.fileName();
        safeName.replace(QLatin1Char('"'), QLatin1Char('_'));

        QByteArray header;
        header.append("HTTP/1.1 200 OK\r\nContent-Type: ");
        header.append(mime.isEmpty() ? QByteArray("application/octet-stream") : mime);
        header.append("\r\nContent-Length: ");
        header.append(QByteArray::number(file.size()));
        header.append("\r\nContent-Disposition: attachment; filename=\"");
        header.append(safeName.toUtf8());
        header.append("\"\r\nConnection: close\r\n\r\n");
        socket->write(header);

        if (parts[0] == "GET") {
          while (!file.atEnd()) {
            socket->write(file.read(65536));
          }
        }
        socket->disconnectFromHost();
        return;
      }
    }
  }

  writeSimpleResponse(socket, "404 Not Found", "text/plain; charset=utf-8", "Not Found");
}
