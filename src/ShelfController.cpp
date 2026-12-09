#include "ShelfController.h"

#include "AppSettings.h"
#include "ShelfModel.h"

#include <KWindowEffects>
#include <LayerShellQt/Window>

#include <QCursor>
#include <QGuiApplication>
#include <QPainterPath>
#include <QRegion>
#include <QScreen>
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

} // namespace

ShelfController::ShelfController(AppSettings *settings, ShelfModel *model, QObject *parent)
  : QObject(parent)
  , m_settings(settings)
  , m_model(model)
{
  m_moveCommitFallbackTimer.setSingleShot(true);
  m_moveCommitFallbackTimer.setInterval(32);
  connect(&m_moveCommitFallbackTimer, &QTimer::timeout, this, [this]() {
    m_moveCommitPending = false;
  });

  if (m_settings) {
    connect(m_settings, &AppSettings::edgeConfigChanged, this, &ShelfController::configureEdgeSurface);
    connect(m_settings, &AppSettings::enableBlurChanged, this, &ShelfController::updateBlurMask);
  }

  if (m_model) {
    connect(m_model, &ShelfModel::dragFinished, this, [this](bool accepted) {
      if (accepted && m_settings && m_settings->autoHideAfterDragOut() && !m_settings->pinned()) {
        hideShelf();
      }
    });
  }
}

bool ShelfController::isWayland() {
  return QGuiApplication::platformName().startsWith(QStringLiteral("wayland"));
}

void ShelfController::attachShelfWindow(QQuickWindow *window) {
  m_shelfWindow = window;
  if (!m_shelfWindow) {
    return;
  }

  connect(m_shelfWindow, &QWindow::visibleChanged, this, [this]() {
    Q_EMIT shelfVisibleChanged();
    if (m_shelfWindow && m_shelfWindow->isVisible()) {
      updateBlurMask();
    }
  });
  connect(m_shelfWindow, &QWindow::widthChanged, this, &ShelfController::updateBlurMask);
  connect(m_shelfWindow, &QWindow::heightChanged, this, &ShelfController::updateBlurMask);
  connect(m_shelfWindow, &QQuickWindow::frameSwapped, this, [this]() {
    m_moveCommitPending = false;
    m_moveCommitFallbackTimer.stop();
  }, Qt::QueuedConnection);

  configureShelfSurface();
}

void ShelfController::attachEdgeWindow(QQuickWindow *window) {
  m_edgeWindow = window;
  if (!m_edgeWindow) {
    return;
  }
  configureEdgeSurface();
}

void ShelfController::attachSettingsWindow(QQuickWindow *window) {
  m_settingsWindow = window;
}

bool ShelfController::shelfVisible() const {
  return m_shelfWindow && m_shelfWindow->isVisible();
}

void ShelfController::configureShelfSurface() {
  if (!m_shelfWindow || !isWayland()) {
    return;
  }

  auto *layer = LayerShellQt::Window::get(m_shelfWindow);
  layer->setLayer(LayerShellQt::Window::LayerOverlay);
  LayerShellQt::Window::Anchors shelfAnchors;
  shelfAnchors.setFlag(LayerShellQt::Window::AnchorTop);
  shelfAnchors.setFlag(LayerShellQt::Window::AnchorLeft);
  layer->setAnchors(shelfAnchors);
  layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
  layer->setExclusiveZone(-1);
  layer->setCloseOnDismissed(false);
  layer->setScope(QStringLiteral("kdropshelf-shelf"));
  setLayerActiveScreen(layer, true);
}

void ShelfController::configureEdgeSurface() {
  if (!m_edgeWindow || !m_settings) {
    return;
  }

  const bool enabled = m_settings->enableEdgeZone();
  if (!enabled) {
    m_edgeWindow->hide();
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

void ShelfController::applyShelfMargins(const QMargins &margins, QScreen *screen) {
  const bool screenChanged = (screen != m_currentScreen);
  m_currentMargins = margins;
  m_currentScreen = screen;

  if (!m_shelfWindow) {
    return;
  }

  if (isWayland()) {
    auto *layer = LayerShellQt::Window::get(m_shelfWindow);
    if (screenChanged || !m_shelfWindow->isVisible()) {
      setLayerScreen(layer, m_shelfWindow, screen);
    }
    layer->setMargins(margins);
    if (m_shelfWindow->isVisible()) {
      m_shelfWindow->update();
    }
  } else {
    const QRect geom = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    m_shelfWindow->setPosition(geom.x() + margins.left(), geom.y() + margins.top());
  }
}

void ShelfController::updateCursorPos(int globalX, int globalY) {
  m_lastCursorPos = QPoint(globalX, globalY);
  m_hasCursorPos = true;
}

void ShelfController::summonAt(int globalX, int globalY, bool activate) {
  if (!m_shelfWindow) {
    return;
  }

  const QPoint pos(globalX, globalY);
  QScreen *screen = QGuiApplication::screenAt(pos);
  if (!screen) {
    screen = QGuiApplication::primaryScreen();
  }

  const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
  const QSize size(
    m_shelfWindow->width() > 0 ? m_shelfWindow->width() : 340,
    m_shelfWindow->height() > 0 ? m_shelfWindow->height() : 280
  );
  const QMargins margins = clampToScreen(pos, size, avail);

  if (isWayland()) {
    auto *layer = LayerShellQt::Window::get(m_shelfWindow);
    setLayerActivateOnShow(layer, activate);
  }

  applyShelfMargins(margins, screen);
  m_shelfWindow->show();
  if (activate) {
    m_shelfWindow->requestActivate();
  }
  updateBlurMask();
}

void ShelfController::summonAtEdge(int localX, int localY) {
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

void ShelfController::showShelf() {
  if (!m_shelfWindow) {
    return;
  }

  QScreen *screen = m_currentScreen ? m_currentScreen.data() : QGuiApplication::primaryScreen();
  if (!m_shelfWindow->isVisible()) {
    if (m_settings && m_settings->spawnNearCursor()) {
      if (m_hasCursorPos) {
        summonAt(m_lastCursorPos.x(), m_lastCursorPos.y(), true);
        return;
      }
      if (!isWayland()) {
        const QPoint pos = QCursor::pos();
        summonAt(pos.x(), pos.y(), true);
        return;
      }
    }

    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    const QSize size(
      m_shelfWindow->width() > 0 ? m_shelfWindow->width() : 340,
      m_shelfWindow->height() > 0 ? m_shelfWindow->height() : 280
    );

    if (m_hasCustomPosition) {
      const int maxLeft = std::max(8, avail.width() - size.width() - 8);
      const int maxTop = std::max(8, avail.height() - size.height() - 8);
      const QMargins clamped(
        std::clamp(m_currentMargins.left(), 8, maxLeft),
        std::clamp(m_currentMargins.top(), 8, maxTop),
        0,
        0
      );
      if (isWayland()) {
        auto *layer = LayerShellQt::Window::get(m_shelfWindow);
        setLayerActivateOnShow(layer, true);
      }
      applyShelfMargins(clamped, screen);
      m_shelfWindow->show();
      m_shelfWindow->requestActivate();
      updateBlurMask();
    } else {
      const QPoint defaultPos(avail.right() - size.width() / 2 - 24, avail.center().y());
      summonAt(defaultPos.x(), defaultPos.y(), true);
    }
  } else {
    m_shelfWindow->requestActivate();
  }
}

void ShelfController::hideShelf() {
  if (m_shelfWindow && m_shelfWindow->isVisible()) {
    m_shelfWindow->hide();
  }
}

void ShelfController::toggleShelf() {
  if (shelfVisible()) {
    hideShelf();
  } else {
    showShelf();
  }
}

void ShelfController::beginWindowDrag() {
  m_moveCommitPending = false;
  m_moveCommitFallbackTimer.stop();
}

void ShelfController::moveBy(int dx, int dy) {
  if (!m_shelfWindow || (dx == 0 && dy == 0)) {
    return;
  }

  if (isWayland() && m_shelfWindow->isVisible()) {
    if (m_moveCommitPending) {
      return;
    }
    m_moveCommitPending = true;
    m_moveCommitFallbackTimer.start();
  }

  QScreen *screen = m_currentScreen
                      ? m_currentScreen.data()
                      : (m_shelfWindow->screen() ? m_shelfWindow->screen() : QGuiApplication::primaryScreen());
  const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
  const int safeW = std::max(1, m_shelfWindow->width());
  const int safeH = std::max(1, m_shelfWindow->height());

  const int maxLeft = std::max(8, avail.width() - safeW - 8);
  const int maxTop = std::max(8, avail.height() - safeH - 8);

  const int newLeft = std::clamp(m_currentMargins.left() + dx, 8, maxLeft);
  const int newTop = std::clamp(m_currentMargins.top() + dy, 8, maxTop);

  m_hasCustomPosition = true;
  applyShelfMargins(QMargins(newLeft, newTop, 0, 0), screen);
}

void ShelfController::endWindowDrag() {
  m_moveCommitPending = false;
  m_moveCommitFallbackTimer.stop();
}

void ShelfController::openSettings() {
  if (!m_settingsWindow) {
    return;
  }
  m_settingsWindow->show();
  m_settingsWindow->raise();
  m_settingsWindow->requestActivate();
}

void ShelfController::updateBlurMask() {
  if (!m_shelfWindow || !m_settings) {
    return;
  }

  const bool blurOn = m_settings->enableBlur() && m_shelfWindow->isVisible();
  if (!blurOn) {
    KWindowEffects::enableBlurBehind(m_shelfWindow, false);
    return;
  }

  QPainterPath path;
  path.addRoundedRect(QRectF(0, 0, m_shelfWindow->width(), m_shelfWindow->height()), 14.0, 14.0);
  const QRegion mask(path.toFillPolygon().toPolygon());
  KWindowEffects::enableBlurBehind(m_shelfWindow, true, mask);
}
