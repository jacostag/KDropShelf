#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTcpServer>

class LanShareServer : public QObject {
  Q_OBJECT

public:
  explicit LanShareServer(QObject *parent = nullptr);
  ~LanShareServer() override;

  bool start(const QStringList &filePaths);
  void stop();

  bool isActive() const;
  QString shareUrl() const { return m_shareUrl; }
  quint16 serverPort() const { return m_server.serverPort(); }
  QString token() const { return m_token; }

Q_SIGNALS:
  void activeChanged();

private:
  void handleNewConnection();
  void handleRequest(QTcpSocket *socket, const QByteArray &requestData);
  static QString detectLanIpv4();

  QTcpServer m_server;
  QStringList m_files;
  QString m_token;
  QString m_shareUrl;
};
