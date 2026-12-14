#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>

class QNetworkAccessManager;

class UpdateChecker : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
  Q_PROPERTY(bool checking READ checking NOTIFY stateChanged)
  Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY stateChanged)
  Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY stateChanged)
  Q_PROPERTY(QString latestReleaseUrl READ latestReleaseUrl NOTIFY stateChanged)
  Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY stateChanged)
  Q_PROPERTY(QString statusKind READ statusKind NOTIFY stateChanged)

public:
  struct ParsedRelease {
    bool valid = false;
    QString version;
    QString htmlUrl;
  };

  explicit UpdateChecker(const QString &currentVersion = QStringLiteral(KDROPSHELF_VERSION),
                         QObject *parent = nullptr);

  QString currentVersion() const { return m_currentVersion; }
  bool checking() const { return m_checking; }
  bool updateAvailable() const { return m_updateAvailable; }
  QString latestVersion() const { return m_latestVersion; }
  QString latestReleaseUrl() const { return m_latestReleaseUrl; }
  QString statusMessage() const { return m_statusMessage; }
  QString statusKind() const { return m_statusKind; }

  Q_INVOKABLE void checkNow();
  Q_INVOKABLE void openLatestRelease() const;
  Q_INVOKABLE void dismissStatus();
  Q_INVOKABLE void reset();

  void setDismissDelayMs(int ms);
  void applyReleasePayload(const QByteArray &payload);
  void applyError(const QString &errorDetail);

  static QString normalizeVersion(const QString &raw);
  static bool isNewerVersion(const QString &current, const QString &candidate);
  static ParsedRelease parseReleasePayload(const QByteArray &payload);

Q_SIGNALS:
  void stateChanged();

private:
  void setStatus(const QString &message, const QString &kind, bool autoDismiss);

  QString m_currentVersion;
  bool m_checking = false;
  bool m_updateAvailable = false;
  QString m_latestVersion;
  QString m_latestReleaseUrl;
  QString m_statusMessage;
  QString m_statusKind;
  QTimer m_dismissTimer;
};
