#include "ShelfController.h"

#include "ActionEngine.h"
#include "AppSettings.h"
#include "ShelfModel.h"
#include "ThumbnailImageProvider.h"

#include <KWindowEffects>
#include <LayerShellQt/Window>

#include <QCoreApplication>
#include <QCursor>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainterPath>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QRegion>
#include <QScreen>
#include <QStandardPaths>
#include <algorithm>

namespace {

template<typename LayerWin>
void setLayerActiveScreen(LayerWin *layer, bool enabled) {
  if constexpr (requires { layer->setWantsToBeOnActiveScreen(enabled); }) {
    layer->setWantsToBeOnActiveScreen(enabled);
  }
}

template<typename LayerWin>
void setLayerScreen(LayerWin *layer, QWindow *window, QScreen *screen) {
  if (window && screen) {
    window->setScreen(screen);
  }
  if constexpr (requires { layer->setScreen(screen); }) {
    if (screen) {
      layer->setScreen(screen);
    } else {
      setLayerActiveScreen(layer, true);
    }
  }
}

template<typename LayerWin>
void setLayerActivateOnShow(LayerWin *layer, bool activate) {
  if constexpr (requires { layer->setActivateOnShow(activate); }) {
    layer->setActivateOnShow(activate);
  }
}

template<typename LayerWin>
void setLayerDesiredSize(LayerWin *layer, const QSize &size) {
  if constexpr (requires { layer->setDesiredSize(size); }) {
    layer->setDesiredSize(size);
  }
}

QString secondaryTempDir(int shelfId) {
  QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
  if (runtimeDir.isEmpty()) {
    runtimeDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
  }
  return QDir(runtimeDir).filePath(
    QStringLiteral("kdropshelf/%1/shelf-%2").arg(QCoreApplication::applicationPid()).arg(shelfId)
  );
}

} // namespace

ShelfController::ShelfController(AppSettings *settings, ShelfModel *model, QObject *parent)
  : QObject(parent)
  , m_settings(settings)
  , m_primaryModel(model)
{
  auto primary = std::make_unique<ShelfSlot>();
  primary->id = 0;
  primary->isSecondary = false;
  primary->title = QStringLiteral("KDropShelf");
  primary->model = m_primaryModel;
  primary->moveCommitFallbackTimer.setSingleShot(true);
  primary->moveCommitFallbackTimer.setInterval(32);
  ShelfSlot *primaryRaw = primary.get();
  connect(&primaryRaw->moveCommitFallbackTimer, &QTimer::timeout, this, [primaryRaw]() {
    primaryRaw->moveCommitPending = false;
  });
  m_shelves.push_back(std::move(primary));

  m_sessionSaveTimer.setSingleShot(true);
  m_sessionSaveTimer.setInterval(300);
  connect(&m_sessionSaveTimer, &QTimer::timeout, this, &ShelfController::saveSession);

  m_qmlTrimTimer.setSingleShot(true);
  m_qmlTrimTimer.setInterval(250);
  connect(&m_qmlTrimTimer, &QTimer::timeout, this, [this]() {
    if (m_qmlEngine) {
      m_qmlEngine->trimComponentCache();
      m_qmlEngine->collectGarbage();
    }
  });

  if (m_settings) {
    connect(m_settings, &AppSettings::edgeConfigChanged, this, &ShelfController::configureEdgeSurface);
    connect(m_settings, &AppSettings::enableBlurChanged, this, &ShelfController::updateBlurMask);
    connect(m_settings, &AppSettings::persistSessionChanged, this, [this]() {
      if (m_settings && m_settings->persistSession()) {
        saveSession();
      } else {
        clearSavedSession();
      }
    });
  }

  if (m_primaryModel) {
    connect(m_primaryModel, &ShelfModel::countChanged, this, &ShelfController::totalItemCountChanged);
    connect(m_primaryModel, &ShelfModel::countChanged, this, &ShelfController::scheduleSessionSave);
    connect(m_primaryModel, &ShelfModel::countChanged, this, [this]() {
      if (ShelfSlot *primary = ensurePrimarySlot()) {
        if (primary->window && primary->window->isVisible()) {
          primary->window->update();
          updateBlurMaskFor(primary);
        }
      }
    });
    connect(m_primaryModel, &ShelfModel::dataChanged, this, &ShelfController::scheduleSessionSave);
    connect(m_primaryModel, &ShelfModel::dataChanged, this, [this]() {
      if (ShelfSlot *primary = ensurePrimarySlot()) {
        if (primary->window && primary->window->isVisible()) {
          primary->window->update();
        }
      }
    });
    connect(m_primaryModel, &ShelfModel::dragFinished, this, [this](bool accepted, bool wasMove, int singleIndex) {
      if (accepted && m_primaryModel) {
        const Qt::DropAction action = wasMove ? Qt::MoveAction : Qt::CopyAction;
        const bool autoClear = m_settings && m_settings->autoClearAfterDragOut();
        m_primaryModel->handleDragCompleted(action, singleIndex, autoClear);
      }
      if (accepted && m_settings && m_settings->autoHideAfterDragOut() && !m_settings->pinned()) {
        hideShelf();
      }
    });
  }
}

ShelfController::~ShelfController() {
  m_qmlTrimTimer.stop();
  if (m_ownsSettingsWindow && m_settingsWindow) {
    m_settingsWindow->hide();
    delete m_settingsWindow;
  }
  if (m_ownsEdgeWindow && m_edgeWindow) {
    m_edgeWindow->hide();
    delete m_edgeWindow;
  }
  for (auto &slot : m_shelves) {
    if (!slot) {
      continue;
    }
    if (slot->isSecondary && m_thumbnailProvider && slot->model) {
      m_thumbnailProvider->removeModel(slot->model);
    }
    if (slot->window) {
      slot->window->hide();
      if (slot->ownsWindow) {
        delete slot->window;
      }
    }
    if (slot->isSecondary && slot->ownsModelAndActions) {
      delete slot->actions;
      delete slot->model;
    }
  }
}

void ShelfController::setQmlEngine(QQmlApplicationEngine *engine) {
  m_qmlEngine = engine;
}

void ShelfController::setQmlEngineFactory(std::function<QQmlApplicationEngine *()> factory) {
  m_qmlEngineFactory = std::move(factory);
}

QQmlApplicationEngine *ShelfController::ensureQmlEngine() {
  if (!m_qmlEngine && m_qmlEngineFactory) {
    m_qmlEngine = m_qmlEngineFactory();
  }
  return m_qmlEngine;
}

void ShelfController::scheduleQmlMemoryTrim() {
  if (m_qmlEngine) {
    m_qmlTrimTimer.start();
  }
}

void ShelfController::setThumbnailProvider(ThumbnailImageProvider *provider) {
  m_thumbnailProvider = provider;
}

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

bool ShelfController::isWayland() {
  return QGuiApplication::platformName().startsWith(QStringLiteral("wayland"));
}

ShelfController::ShelfSlot *ShelfController::findShelf(int shelfId) const {
  for (const auto &slot : m_shelves) {
    if (slot && slot->id == shelfId) {
      return slot.get();
    }
  }
  return nullptr;
}

ShelfController::ShelfSlot *ShelfController::ensurePrimarySlot() {
  return findShelf(0);
}

void ShelfController::wireShelfWindow(ShelfSlot *slot, QQuickWindow *window) {
  if (!slot || !window) {
    return;
  }

  slot->window = window;
  window->setPersistentSceneGraph(false);
  window->setPersistentGraphics(false);
  const int shelfId = slot->id;

  connect(window, &QWindow::visibleChanged, this, [this, shelfId]() {
    Q_EMIT shelfVisibleChanged();
    if (ShelfSlot *s = findShelf(shelfId)) {
      if (s->window && s->window->isVisible()) {
        updateBlurMaskFor(s);
      } else {
        scheduleQmlMemoryTrim();
      }
    }
  });
  connect(window, &QWindow::widthChanged, this, [this, shelfId]() {
    if (ShelfSlot *s = findShelf(shelfId)) {
      updateBlurMaskFor(s);
    }
  });
  connect(window, &QWindow::heightChanged, this, [this, shelfId]() {
    if (ShelfSlot *s = findShelf(shelfId)) {
      updateBlurMaskFor(s);
    }
  });
  connect(window, &QQuickWindow::frameSwapped, this, [this, shelfId]() {
    if (ShelfSlot *s = findShelf(shelfId)) {
      s->moveCommitPending = false;
      s->moveCommitFallbackTimer.stop();
    }
  }, Qt::QueuedConnection);

  configureShelfSurface(slot);
}

void ShelfController::attachShelfWindow(QQuickWindow *window) {
  ShelfSlot *primary = ensurePrimarySlot();
  if (!primary || !window) {
    return;
  }
  wireShelfWindow(primary, window);
}

void ShelfController::attachEdgeWindow(QQuickWindow *window) {
  m_edgeWindow = window;
  m_ownsEdgeWindow = false;
  if (!m_edgeWindow) {
    return;
  }
  m_edgeWindow->setPersistentSceneGraph(false);
  m_edgeWindow->setPersistentGraphics(false);
  configureEdgeSurface();
}

void ShelfController::attachSettingsWindow(QQuickWindow *window) {
  m_settingsWindow = window;
  m_ownsSettingsWindow = false;
  if (m_settingsWindow) {
    m_settingsWindow->setPersistentSceneGraph(false);
    m_settingsWindow->setPersistentGraphics(false);
  }
}

bool ShelfController::ensurePrimaryShelfWindow() {
  ShelfSlot *primary = ensurePrimarySlot();
  if (!primary) {
    return false;
  }
  if (primary->window) {
    return true;
  }
  QQmlApplicationEngine *engine = ensureQmlEngine();
  if (!engine) {
    return false;
  }

  QQmlComponent component(engine, QStringLiteral("KDropShelf"), QStringLiteral("ShelfWindow"));
  QVariantMap props;
  if (!primary->title.trimmed().isEmpty()) {
    props.insert(QStringLiteral("shelfTitle"), primary->title);
  }
  QObject *obj = component.createWithInitialProperties(props);
  auto *window = qobject_cast<QQuickWindow *>(obj);
  if (!window) {
    delete obj;
    return false;
  }
  primary->ownsWindow = true;
  wireShelfWindow(primary, window);
  return true;
}

bool ShelfController::ensureEdgeWindow() {
  if (m_edgeWindow) {
    return true;
  }
  QQmlApplicationEngine *engine = ensureQmlEngine();
  if (!engine) {
    return false;
  }

  QQmlComponent component(engine, QStringLiteral("KDropShelf"), QStringLiteral("EdgeTriggerWindow"));
  QObject *obj = component.create();
  auto *window = qobject_cast<QQuickWindow *>(obj);
  if (!window) {
    delete obj;
    return false;
  }
  window->setPersistentSceneGraph(false);
  window->setPersistentGraphics(false);
  m_edgeWindow = window;
  m_ownsEdgeWindow = true;
  return true;
}

bool ShelfController::ensureSettingsWindow() {
  if (m_settingsWindow) {
    return true;
  }
  QQmlApplicationEngine *engine = ensureQmlEngine();
  if (!engine) {
    return false;
  }

  QQmlComponent component(engine, QStringLiteral("KDropShelf"), QStringLiteral("SettingsWindow"));
  QObject *obj = component.create();
  auto *window = qobject_cast<QQuickWindow *>(obj);
  if (!window) {
    delete obj;
    return false;
  }
  window->setPersistentSceneGraph(false);
  window->setPersistentGraphics(false);
  m_settingsWindow = window;
  m_ownsSettingsWindow = true;

  auto wasShown = std::make_shared<bool>(false);
  connect(window, &QWindow::visibleChanged, this, [this, window, wasShown](bool visible) {
    if (visible) {
      *wasShown = true;
      return;
    }
    if (*wasShown && m_settingsWindow == window && m_ownsSettingsWindow) {
      m_settingsWindow = nullptr;
      m_ownsSettingsWindow = false;
      window->deleteLater();
      scheduleQmlMemoryTrim();
    }
  });
  return true;
}

void ShelfController::syncEdgeWindow() {
  configureEdgeSurface();
}

bool ShelfController::shelfVisible() const {
  for (const auto &slot : m_shelves) {
    if (slot && slot->window && slot->window->isVisible()) {
      return true;
    }
  }
  return false;
}

int ShelfController::shelfCount() const {
  return static_cast<int>(m_shelves.size());
}

int ShelfController::totalItemCount() const {
  int total = 0;
  for (const auto &slot : m_shelves) {
    if (slot && slot->model) {
      total += slot->model->count();
    }
  }
  return total;
}

void ShelfController::setTriggersPaused(bool paused) {
  if (m_triggersPaused == paused) {
    return;
  }
  m_triggersPaused = paused;
  configureEdgeSurface();
  Q_EMIT triggersPausedChanged();
}

void ShelfController::toggleTriggersPaused() {
  setTriggersPaused(!m_triggersPaused);
}

QMargins ShelfController::currentMargins(int shelfId) const {
  if (const ShelfSlot *slot = findShelf(shelfId)) {
    return slot->currentMargins;
  }
  return {};
}

bool ShelfController::hasCustomPosition(int shelfId) const {
  if (const ShelfSlot *slot = findShelf(shelfId)) {
    return slot->hasCustomPosition;
  }
  return false;
}

QString ShelfController::shelfTitle(int shelfId) const {
  if (const ShelfSlot *slot = findShelf(shelfId)) {
    return slot->title;
  }
  return {};
}

ShelfModel *ShelfController::modelForShelf(int shelfId) const {
  if (const ShelfSlot *slot = findShelf(shelfId)) {
    return slot->model;
  }
  return nullptr;
}

QVector<int> ShelfController::shelfIds() const {
  QVector<int> ids;
  ids.reserve(static_cast<qsizetype>(m_shelves.size()));
  for (const auto &slot : m_shelves) {
    if (slot) {
      ids.append(slot->id);
    }
  }
  return ids;
}

bool ShelfController::isShelfVisible(int shelfId) const {
  const ShelfSlot *slot = findShelf(shelfId);
  return slot && slot->window && slot->window->isVisible();
}

bool ShelfController::isShelfPinned(int shelfId) const {
  const ShelfSlot *slot = findShelf(shelfId);
  return slot && slot->pinned;
}

int ShelfController::createShelf(const QString &title, int sourceShelfId) {
  const int newId = m_nextShelfId++;
  const QString resolvedTitle = title.trimmed().isEmpty()
                                  ? QStringLiteral("Shelf %1").arg(newId + 1)
                                  : title.trimmed();

  auto slot = std::make_unique<ShelfSlot>();
  slot->id = newId;
  slot->isSecondary = true;
  slot->title = resolvedTitle;
  slot->model = new ShelfModel(secondaryTempDir(newId));
  slot->actions = new ActionEngine(slot->model, m_settings);
  slot->ownsModelAndActions = true;
  slot->moveCommitFallbackTimer.setSingleShot(true);
  slot->moveCommitFallbackTimer.setInterval(32);

  ShelfSlot *slotRaw = slot.get();
  connect(&slotRaw->moveCommitFallbackTimer, &QTimer::timeout, this, [this, newId]() {
    if (ShelfSlot *s = findShelf(newId)) {
      s->moveCommitPending = false;
    }
  });
  connect(slotRaw->model, &ShelfModel::countChanged, this, &ShelfController::totalItemCountChanged);
  connect(slotRaw->model, &ShelfModel::countChanged, this, &ShelfController::scheduleSessionSave);
  connect(slotRaw->model, &ShelfModel::dataChanged, this, &ShelfController::scheduleSessionSave);
  connect(slotRaw->model, &ShelfModel::dragFinished, this, [this, newId](bool accepted, bool wasMove, int singleIndex) {
    if (ShelfSlot *s = findShelf(newId)) {
      if (accepted && s->model) {
        const Qt::DropAction action = wasMove ? Qt::MoveAction : Qt::CopyAction;
        const bool autoClear = m_settings && m_settings->autoClearAfterDragOut();
        s->model->handleDragCompleted(action, singleIndex, autoClear);
      }
      if (accepted && m_settings && m_settings->autoHideAfterDragOut() && !s->pinned) {
        if (s->window) {
          s->window->hide();
        }
      }
    }
  });

  if (m_thumbnailProvider) {
    m_thumbnailProvider->addModel(slotRaw->model);
  }

  QQuickWindow *window = nullptr;
  if (QQmlApplicationEngine *engine = ensureQmlEngine()) {
    QQmlComponent component(engine, QStringLiteral("KDropShelf"), QStringLiteral("ShelfWindow"));
    QVariantMap props;
    props.insert(QStringLiteral("shelfId"), newId);
    props.insert(QStringLiteral("isSecondary"), true);
    props.insert(QStringLiteral("shelfTitle"), resolvedTitle);
    props.insert(QStringLiteral("model"), QVariant::fromValue(slotRaw->model));
    props.insert(QStringLiteral("actions"), QVariant::fromValue(slotRaw->actions));
    QObject *obj = component.createWithInitialProperties(props);
    window = qobject_cast<QQuickWindow *>(obj);
    if (!window) {
      delete obj;
      if (m_thumbnailProvider) {
        m_thumbnailProvider->removeModel(slotRaw->model);
      }
      delete slotRaw->actions;
      delete slotRaw->model;
      return -1;
    }
    slot->ownsWindow = true;
  } else {
    window = new QQuickWindow();
    window->resize(348, 276);
    slot->ownsWindow = true;
  }

  // Determine spawn position: offset from visible source shelf, or near cursor
  QScreen *screen = QGuiApplication::primaryScreen();
  QMargins targetMargins(48, 48, 0, 0);
  const QSize size(
    window->width() > 0 ? window->width() : 348,
    window->height() > 0 ? window->height() : 276
  );

  const ShelfSlot *source = findShelf(sourceShelfId);
  if (source && source->window && source->window->isVisible()) {
    screen = source->currentScreen ? source->currentScreen.data() : screen;
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    const int maxLeft = std::max(8, avail.width() - size.width() - 8);
    const int maxTop = std::max(8, avail.height() - size.height() - 8);
    int left = source->currentMargins.left() + 36;
    if (left > maxLeft) {
      left = std::max(8, source->currentMargins.left() - 36);
    }
    int top = source->currentMargins.top() + 36;
    if (top > maxTop) {
      top = std::max(8, source->currentMargins.top() - 36);
    }
    targetMargins = QMargins(std::clamp(left, 8, maxLeft), std::clamp(top, 8, maxTop), 0, 0);
  } else if (m_settings && m_settings->spawnNearCursor() && m_hasCursorPos) {
    QScreen *cursorScreen = QGuiApplication::screenAt(m_lastCursorPos);
    if (cursorScreen) {
      screen = cursorScreen;
    }
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    targetMargins = clampToScreen(m_lastCursorPos, size, avail);
  } else {
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    const QPoint defaultPos(avail.center().x(), avail.center().y());
    targetMargins = clampToScreen(defaultPos, size, avail);
  }

  slot->hasCustomPosition = true;
  m_shelves.push_back(std::move(slot));
  wireShelfWindow(slotRaw, window);
  showSlotAt(slotRaw, targetMargins, screen, true);

  Q_EMIT shelfCountChanged();
  Q_EMIT totalItemCountChanged();
  scheduleSessionSave();
  return newId;
}

void ShelfController::closeShelf(int shelfId) {
  if (shelfId == 0) {
    hideShelf();
    return;
  }

  for (size_t i = 0; i < m_shelves.size(); ++i) {
    if (m_shelves[i] && m_shelves[i]->id == shelfId) {
      std::unique_ptr<ShelfSlot> removed = std::move(m_shelves[i]);
      m_shelves.erase(m_shelves.begin() + static_cast<std::ptrdiff_t>(i));

      if (m_thumbnailProvider && removed->model) {
        m_thumbnailProvider->removeModel(removed->model);
      }
      if (removed->window) {
        removed->window->hide();
        if (removed->ownsWindow) {
          removed->window->deleteLater();
        }
      }
      if (removed->ownsModelAndActions) {
        if (removed->actions) {
          removed->actions->deleteLater();
        }
        if (removed->model) {
          removed->model->clear();
          removed->model->deleteLater();
        }
      }

      Q_EMIT shelfCountChanged();
      Q_EMIT totalItemCountChanged();
      Q_EMIT shelfVisibleChanged();
      scheduleSessionSave();
      scheduleQmlMemoryTrim();
      return;
    }
  }
}

void ShelfController::setShelfTitle(int shelfId, const QString &title) {
  ShelfSlot *slot = findShelf(shelfId);
  if (!slot) {
    return;
  }
  const QString cleaned = title.trimmed();
  if (cleaned.isEmpty()) {
    return;
  }
  slot->title = cleaned;
  if (slot->window) {
    slot->window->setProperty("shelfTitle", cleaned);
  }
  scheduleSessionSave();
}

void ShelfController::setShelfPinned(int shelfId, bool pinned) {
  ShelfSlot *slot = findShelf(shelfId);
  if (!slot) {
    return;
  }
  slot->pinned = pinned;
  scheduleSessionSave();
}

void ShelfController::configureShelfSurface(ShelfSlot *slot) {
  if (!slot || !slot->window || !isWayland()) {
    return;
  }

  auto *layer = LayerShellQt::Window::get(slot->window);
  layer->setLayer(LayerShellQt::Window::LayerOverlay);
  LayerShellQt::Window::Anchors shelfAnchors;
  shelfAnchors.setFlag(LayerShellQt::Window::AnchorTop);
  shelfAnchors.setFlag(LayerShellQt::Window::AnchorLeft);
  layer->setAnchors(shelfAnchors);
  layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
  layer->setExclusiveZone(-1);
  layer->setCloseOnDismissed(false);
  layer->setScope(slot->id == 0
                    ? QStringLiteral("kdropshelf-shelf")
                    : QStringLiteral("kdropshelf-shelf-%1").arg(slot->id));
  setLayerActiveScreen(layer, true);
}

void ShelfController::configureEdgeSurface() {
  if (!m_settings) {
    return;
  }

  const bool enabled = m_settings->enableEdgeZone() && !m_triggersPaused;
  if (!enabled) {
    if (m_edgeWindow) {
      m_edgeWindow->hide();
      if (!m_settings->enableEdgeZone() && m_ownsEdgeWindow) {
        QQuickWindow *oldEdge = m_edgeWindow;
        m_edgeWindow = nullptr;
        m_ownsEdgeWindow = false;
        oldEdge->deleteLater();
        scheduleQmlMemoryTrim();
      }
    }
    return;
  }

  if (!m_edgeWindow && !ensureEdgeWindow()) {
    return;
  }

  const QString anchor = m_settings->edgeAnchor();
  const int stripPx = m_settings->edgeStripWidthPx();
  const bool isTop = (anchor == QStringLiteral("top"));

  if (isWayland()) {
    const bool wasVisible = m_edgeWindow->isVisible();
    if (wasVisible) {
      m_edgeWindow->hide();
    }

    auto *layer = LayerShellQt::Window::get(m_edgeWindow);
    layer->setLayer(LayerShellQt::Window::LayerOverlay);
    layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
    layer->setExclusiveZone(-1);
    setLayerActivateOnShow(layer, false);
    layer->setCloseOnDismissed(false);
    layer->setScope(QStringLiteral("kdropshelf-edge"));
    setLayerActiveScreen(layer, true);

    LayerShellQt::Window::Anchors anchors;
    if (anchor == QStringLiteral("left")) {
      anchors.setFlag(LayerShellQt::Window::AnchorLeft);
      anchors.setFlag(LayerShellQt::Window::AnchorTop);
      anchors.setFlag(LayerShellQt::Window::AnchorBottom);
    } else if (isTop) {
      anchors.setFlag(LayerShellQt::Window::AnchorTop);
      anchors.setFlag(LayerShellQt::Window::AnchorLeft);
      anchors.setFlag(LayerShellQt::Window::AnchorRight);
    } else {
      anchors.setFlag(LayerShellQt::Window::AnchorRight);
      anchors.setFlag(LayerShellQt::Window::AnchorTop);
      anchors.setFlag(LayerShellQt::Window::AnchorBottom);
    }
    layer->setAnchors(anchors);
    layer->setMargins(QMargins(0, 0, 0, 0));

    QScreen *primary = QGuiApplication::primaryScreen();
    const QRect geom = primary ? primary->geometry() : QRect(0, 0, 1920, 1080);
    if (isTop) {
      m_edgeWindow->resize(geom.width(), stripPx);
      setLayerDesiredSize(layer, QSize(0, stripPx));
    } else {
      m_edgeWindow->resize(stripPx, geom.height());
      setLayerDesiredSize(layer, QSize(stripPx, 0));
    }

    m_edgeWindow->show();
  }
}

QMargins ShelfController::clampToScreen(const QPoint &cursorGlobalPos,
                                        const QSize &shelfSize,
                                        const QRect &screenAvailableGeom,
                                        int padding) {
  constexpr int kCursorOffsetPx = 24;
  const int safeW = std::max(1, shelfSize.width());
  const int safeH = std::max(1, shelfSize.height());

  const int cursorLocalX = cursorGlobalPos.x() - screenAvailableGeom.x();
  int localX = cursorLocalX + kCursorOffsetPx;
  if (localX + safeW + padding > screenAvailableGeom.width()) {
    localX = cursorLocalX - safeW - kCursorOffsetPx;
  }
  const int localY = cursorGlobalPos.y() - screenAvailableGeom.y() - 36;

  const int maxLeft = std::max(padding, screenAvailableGeom.width() - safeW - padding);
  const int maxTop = std::max(padding, screenAvailableGeom.height() - safeH - padding);

  const int clampedLeft = std::clamp(localX, padding, maxLeft);
  const int clampedTop = std::clamp(localY, padding, maxTop);

  return QMargins(clampedLeft, clampedTop, 0, 0);
}

void ShelfController::applyShelfMargins(ShelfSlot *slot, const QMargins &margins, QScreen *screen) {
  if (!slot) {
    return;
  }

  const bool screenChanged = (screen != slot->currentScreen);
  slot->currentMargins = margins;
  slot->currentScreen = screen;

  if (!slot->window) {
    return;
  }

  if (isWayland()) {
    auto *layer = LayerShellQt::Window::get(slot->window);
    if (screenChanged || !slot->window->isVisible()) {
      setLayerScreen(layer, slot->window, screen);
    }
    layer->setMargins(margins);
    if (slot->window->isVisible()) {
      slot->window->update();
    }
  } else {
    const QRect geom = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    slot->window->setPosition(geom.x() + margins.left(), geom.y() + margins.top());
  }
}

void ShelfController::showSlotAt(ShelfSlot *slot, const QMargins &margins, QScreen *screen, bool activate) {
  if (!slot || !slot->window) {
    return;
  }

  if (isWayland()) {
    auto *layer = LayerShellQt::Window::get(slot->window);
    setLayerActivateOnShow(layer, activate);
  }

  applyShelfMargins(slot, margins, screen);
  slot->window->show();
  if (activate) {
    slot->window->requestActivate();
  }
  updateBlurMaskFor(slot);
}

void ShelfController::updateCursorPos(int globalX, int globalY) {
  m_lastCursorPos = QPoint(globalX, globalY);
  m_hasCursorPos = true;
}

void ShelfController::summonAt(int globalX, int globalY, bool activate) {
  if (!ensurePrimaryShelfWindow()) {
    return;
  }
  ShelfSlot *primary = ensurePrimarySlot();
  if (!primary || !primary->window) {
    return;
  }

  const QPoint pos(globalX, globalY);
  QScreen *screen = QGuiApplication::screenAt(pos);
  if (!screen) {
    screen = QGuiApplication::primaryScreen();
  }

  const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
  const QSize size(
    primary->window->width() > 0 ? primary->window->width() : 340,
    primary->window->height() > 0 ? primary->window->height() : 280
  );
  const QMargins margins = clampToScreen(pos, size, avail);
  showSlotAt(primary, margins, screen, activate);
}

void ShelfController::summonAtEdge(int localX, int localY) {
  if (m_triggersPaused) {
    return;
  }
  QScreen *screen = (m_edgeWindow && m_edgeWindow->screen())
                      ? m_edgeWindow->screen()
                      : QGuiApplication::primaryScreen();
  const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
  const QString anchor = m_settings ? m_settings->edgeAnchor() : QStringLiteral("right");

  QPoint targetPos = avail.center();
  if (anchor == QStringLiteral("left")) {
    targetPos = QPoint(avail.left() + 190, avail.top() + localY);
  } else if (anchor == QStringLiteral("top")) {
    targetPos = QPoint(avail.left() + localX, avail.top() + 56);
  } else {
    targetPos = QPoint(avail.right() - 190, avail.top() + localY);
  }

  summonAt(targetPos.x(), targetPos.y(), false);
}

void ShelfController::showShelf(bool activate) {
  if (!ensurePrimaryShelfWindow()) {
    return;
  }
  ShelfSlot *primary = ensurePrimarySlot();
  if (!primary || !primary->window) {
    return;
  }

  QScreen *screen = primary->currentScreen ? primary->currentScreen.data() : QGuiApplication::primaryScreen();
  if (!primary->window->isVisible()) {
    if (m_settings && m_settings->spawnNearCursor()) {
      if (m_hasCursorPos) {
        summonAt(m_lastCursorPos.x(), m_lastCursorPos.y(), activate);
        return;
      }
      if (!isWayland()) {
        const QPoint pos = QCursor::pos();
        summonAt(pos.x(), pos.y(), activate);
        return;
      }
    }

    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    const QSize size(
      primary->window->width() > 0 ? primary->window->width() : 340,
      primary->window->height() > 0 ? primary->window->height() : 280
    );

    if (primary->hasCustomPosition) {
      const int maxLeft = std::max(8, avail.width() - size.width() - 8);
      const int maxTop = std::max(8, avail.height() - size.height() - 8);
      const QMargins clamped(
        std::clamp(primary->currentMargins.left(), 8, maxLeft),
        std::clamp(primary->currentMargins.top(), 8, maxTop),
        0,
        0
      );
      showSlotAt(primary, clamped, screen, activate);
    } else {
      const QPoint defaultPos(avail.right() - size.width() / 2 - 24, avail.center().y());
      summonAt(defaultPos.x(), defaultPos.y(), activate);
    }
  } else {
    primary->window->update();
    updateBlurMaskFor(primary);
    if (activate) {
      primary->window->requestActivate();
    }
  }
}

void ShelfController::hideShelf() {
  hideShelfFor(0);
}

void ShelfController::showShelfFor(int shelfId, bool activate) {
  if (shelfId == 0) {
    showShelf(activate);
    return;
  }
  ShelfSlot *slot = findShelf(shelfId);
  if (!slot || !slot->window) {
    return;
  }
  QScreen *screen = slot->currentScreen ? slot->currentScreen.data() : QGuiApplication::primaryScreen();
  showSlotAt(slot, slot->currentMargins, screen, activate);
}

void ShelfController::hideShelfFor(int shelfId) {
  if (ShelfSlot *slot = findShelf(shelfId)) {
    if (slot->window && slot->window->isVisible()) {
      slot->window->hide();
    }
  }
}

void ShelfController::toggleShelfFor(int shelfId) {
  if (shelfId == 0) {
    toggleShelf();
    return;
  }
  if (isShelfVisible(shelfId)) {
    hideShelfFor(shelfId);
  } else {
    showShelfFor(shelfId);
  }
}

void ShelfController::toggleShelf() {
  if (shelfVisible()) {
    for (auto &slot : m_shelves) {
      if (slot && slot->window) {
        slot->wasVisibleBeforeToggle = slot->window->isVisible();
        if (slot->window->isVisible()) {
          slot->window->hide();
        }
      }
    }
    return;
  }

  bool restoredAny = false;
  for (auto &slot : m_shelves) {
    if (!slot || !slot->window || !slot->wasVisibleBeforeToggle) {
      continue;
    }
    slot->wasVisibleBeforeToggle = false;
    if (slot->id == 0) {
      showShelf();
    } else {
      QScreen *screen = slot->currentScreen ? slot->currentScreen.data() : QGuiApplication::primaryScreen();
      showSlotAt(slot.get(), slot->currentMargins, screen, false);
    }
    restoredAny = true;
  }

  if (!restoredAny) {
    showShelf();
  }
}

void ShelfController::beginWindowDragFor(int shelfId) {
  if (ShelfSlot *slot = findShelf(shelfId)) {
    slot->moveCommitPending = false;
    slot->moveCommitFallbackTimer.stop();
  }
}

void ShelfController::moveByFor(int shelfId, int dx, int dy) {
  ShelfSlot *slot = findShelf(shelfId);
  if (!slot || !slot->window || (dx == 0 && dy == 0)) {
    return;
  }

  if (isWayland() && slot->window->isVisible()) {
    if (slot->moveCommitPending) {
      return;
    }
    slot->moveCommitPending = true;
    slot->moveCommitFallbackTimer.start();
  }

  QScreen *screen = slot->currentScreen
                      ? slot->currentScreen.data()
                      : (slot->window->screen() ? slot->window->screen() : QGuiApplication::primaryScreen());
  const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
  const int safeW = std::max(1, slot->window->width());
  const int safeH = std::max(1, slot->window->height());

  const int maxLeft = std::max(8, avail.width() - safeW - 8);
  const int maxTop = std::max(8, avail.height() - safeH - 8);

  const int newLeft = std::clamp(slot->currentMargins.left() + dx, 8, maxLeft);
  const int newTop = std::clamp(slot->currentMargins.top() + dy, 8, maxTop);

  slot->hasCustomPosition = true;
  applyShelfMargins(slot, QMargins(newLeft, newTop, 0, 0), screen);
}

void ShelfController::endWindowDragFor(int shelfId) {
  if (ShelfSlot *slot = findShelf(shelfId)) {
    slot->moveCommitPending = false;
    slot->moveCommitFallbackTimer.stop();
    scheduleSessionSave();
  }
}

void ShelfController::openSettings() {
  if (!ensureSettingsWindow() || !m_settingsWindow) {
    return;
  }
  m_settingsWindow->show();
  m_settingsWindow->raise();
  m_settingsWindow->requestActivate();
}

void ShelfController::updateBlurMaskFor(ShelfSlot *slot) {
  if (!slot || !slot->window || !m_settings) {
    return;
  }

  const bool blurOn = m_settings->enableBlur() && slot->window->isVisible();
  if (!blurOn) {
    KWindowEffects::enableBlurBehind(slot->window, false);
    return;
  }

  QPainterPath path;
  path.addRoundedRect(QRectF(0, 0, slot->window->width(), slot->window->height()), 14.0, 14.0);
  const QRegion mask(path.toFillPolygon().toPolygon());
  KWindowEffects::enableBlurBehind(slot->window, true, mask);
}

void ShelfController::updateBlurMask() {
  for (auto &slot : m_shelves) {
    updateBlurMaskFor(slot.get());
  }
}
