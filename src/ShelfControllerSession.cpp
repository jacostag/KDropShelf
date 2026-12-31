#include "ShelfController.h"

#include "AppSettings.h"
#include "ShelfModel.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

void ShelfController::setSessionStateDir(const QString &dirPath) {
  m_sessionStateDir = dirPath;
}

QString ShelfController::resolvedSessionStateDir() const {
  if (!m_sessionStateDir.isEmpty()) {
    return m_sessionStateDir;
  }
  QString stateHome = qEnvironmentVariable("XDG_STATE_HOME");
  if (stateHome.isEmpty()) {
    stateHome = QDir::homePath() + QStringLiteral("/.local/state");
  }
  return QDir(stateHome).filePath(QStringLiteral("kdropshelf"));
}

void ShelfController::scheduleSessionSave() {
  if (m_restoringSession || !m_settings || !m_settings->persistSession()) {
    return;
  }
  m_sessionSaveTimer.start();
}

void ShelfController::saveSession() {
  if (m_restoringSession || !m_settings || !m_settings->persistSession()) {
    return;
  }

  const QString stateDir = resolvedSessionStateDir();
  QDir dir(stateDir);
  if (!dir.exists()) {
    dir.mkpath(QStringLiteral("."));
  }

  const QString tempBlobDir = dir.filePath(QStringLiteral("blobs.new"));
  const QString finalBlobDir = dir.filePath(QStringLiteral("blobs"));
  QDir(tempBlobDir).removeRecursively();

  QJsonArray shelvesArr;
  for (const auto &slot : m_shelves) {
    if (!slot) {
      continue;
    }
    QJsonObject sObj;
    sObj.insert(QStringLiteral("isSecondary"), slot->isSecondary);
    sObj.insert(QStringLiteral("title"), slot->title);
    sObj.insert(QStringLiteral("pinned"), slot->isSecondary ? slot->pinned : (m_settings && m_settings->pinned()));
    sObj.insert(QStringLiteral("hasCustomPosition"), slot->hasCustomPosition);
    sObj.insert(QStringLiteral("marginLeft"), slot->currentMargins.left());
    sObj.insert(QStringLiteral("marginTop"), slot->currentMargins.top());
    sObj.insert(QStringLiteral("items"), slot->model ? slot->model->toJson(tempBlobDir) : QJsonArray());
    shelvesArr.append(sObj);
  }

  QJsonObject root;
  root.insert(QStringLiteral("version"), 1);
  root.insert(QStringLiteral("shelves"), shelvesArr);

  QDir(finalBlobDir).removeRecursively();
  if (QDir(tempBlobDir).exists()) {
    QDir().rename(tempBlobDir, finalBlobDir);
  }

  QFile out(dir.filePath(QStringLiteral("session.json")));
  if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    out.close();
  }
}

void ShelfController::restoreSession() {
  if (!m_settings || !m_settings->persistSession()) {
    return;
  }

  const QString stateDir = resolvedSessionStateDir();
  QFile in(QDir(stateDir).filePath(QStringLiteral("session.json")));
  if (!in.exists() || !in.open(QIODevice::ReadOnly)) {
    return;
  }

  const QJsonDocument doc = QJsonDocument::fromJson(in.readAll());
  in.close();
  if (!doc.isObject()) {
    return;
  }

  const QString blobDir = QDir(stateDir).filePath(QStringLiteral("blobs"));
  const QJsonArray shelvesArr = doc.object().value(QStringLiteral("shelves")).toArray();

  m_restoringSession = true;
  for (const QJsonValue &val : shelvesArr) {
    const QJsonObject sObj = val.toObject();
    const bool isSecondary = sObj.value(QStringLiteral("isSecondary")).toBool(false);
    const QString title = sObj.value(QStringLiteral("title")).toString();
    const bool pinned = sObj.value(QStringLiteral("pinned")).toBool(false);
    const bool hasCustomPos = sObj.value(QStringLiteral("hasCustomPosition")).toBool(false);
    const QMargins margins(
      sObj.value(QStringLiteral("marginLeft")).toInt(48),
      sObj.value(QStringLiteral("marginTop")).toInt(48),
      0,
      0
    );
    const QJsonArray items = sObj.value(QStringLiteral("items")).toArray();

    if (!isSecondary) {
      if (ShelfSlot *primary = ensurePrimarySlot()) {
        if (!title.trimmed().isEmpty()) {
          setShelfTitle(0, title);
        }
        primary->hasCustomPosition = hasCustomPos;
        primary->currentMargins = margins;
        if (primary->model) {
          primary->model->loadFromJson(items, blobDir);
        }
        if (pinned) {
          showShelf();
        }
      }
    } else {
      const int id = createShelf(title, 0);
      if (ShelfSlot *slot = findShelf(id)) {
        slot->pinned = pinned;
        slot->hasCustomPosition = hasCustomPos;
        slot->currentMargins = margins;
        if (slot->window) {
          slot->window->setProperty("localPinned", pinned);
        }
        if (slot->model) {
          slot->model->loadFromJson(items, blobDir);
        }
        if (slot->window) {
          if (pinned) {
            QScreen *screen = slot->currentScreen ? slot->currentScreen.data() : QGuiApplication::primaryScreen();
            showSlotAt(slot, margins, screen, false);
          } else {
            slot->wasVisibleBeforeToggle = true;
            slot->window->hide();
          }
        }
      }
    }
  }
  m_restoringSession = false;
  Q_EMIT totalItemCountChanged();
}

void ShelfController::clearSavedSession() {
  m_sessionSaveTimer.stop();
  const QString stateDir = resolvedSessionStateDir();
  QFile::remove(QDir(stateDir).filePath(QStringLiteral("session.json")));
  QDir(QDir(stateDir).filePath(QStringLiteral("blobs"))).removeRecursively();
  QDir(QDir(stateDir).filePath(QStringLiteral("blobs.new"))).removeRecursively();
}
