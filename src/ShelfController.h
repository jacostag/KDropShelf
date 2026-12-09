#pragma once

#include <QMargins>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QQuickWindow>
#include <QRect>
#include <QSize>
#include <QTimer>

class AppSettings;
class ShelfModel;
class QScreen;

class ShelfController : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool shelfVisible READ shelfVisible NOTIFY shelfVisibleChanged)

public:
  explicit ShelfController(AppSettings *settings, ShelfModel *model, QObject *parent = nullptr);

  void attachShelfWindow(QQuickWindow *window);
  void attachEdgeWindow(QQuickWindow *window);
  void attachSettingsWindow(QQuickWindow *window);

  bool shelfVisible() const;
  QMargins currentMargins() const { return m_currentMargins; }
  bool hasCustomPosition() const { return m_hasCustomPosition; }

  Q_INVOKABLE void summonAt(int globalX, int globalY, bool activate = false);
  Q_INVOKABLE void updateCursorPos(int globalX, int globalY);
  Q_INVOKABLE void summonAtEdge(int localX, int localY);
  Q_INVOKABLE void showShelf();
  Q_INVOKABLE void hideShelf();
  Q_INVOKABLE void toggleShelf();
  Q_INVOKABLE void beginWindowDrag();
  Q_INVOKABLE void moveBy(int dx, int dy);
  Q_INVOKABLE void endWindowDrag();
  Q_INVOKABLE void openSettings();
  Q_INVOKABLE void updateBlurMask();

  static QMargins clampToScreen(const QPoint &cursorGlobalPos,
                                const QSize &shelfSize,
                                const QRect &screenAvailableGeom,
                                int padding = 12);

Q_SIGNALS:
  void shelfVisibleChanged();

private:
  void configureShelfSurface();
  void configureEdgeSurface();
  void applyShelfMargins(const QMargins &margins, QScreen *screen);
  static bool isWayland();

  AppSettings *m_settings = nullptr;
  ShelfModel *m_model = nullptr;
  QPointer<QQuickWindow> m_shelfWindow;
  QPointer<QQuickWindow> m_edgeWindow;
  QPointer<QQuickWindow> m_settingsWindow;
  QMargins m_currentMargins{48, 48, 0, 0};
  QPointer<QScreen> m_currentScreen;
  QPoint m_lastCursorPos;
  bool m_hasCursorPos = false;
  bool m_hasCustomPosition = false;
  bool m_moveCommitPending = false;
  QTimer m_moveCommitFallbackTimer;
};
