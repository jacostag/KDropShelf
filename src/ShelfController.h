#pragma once

#include <QMargins>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QQuickWindow>
#include <QRect>
#include <QSize>
#include <QString>
#include <QTimer>
#include <functional>
#include <memory>
#include <vector>

class ActionEngine;
class AppSettings;
class QQmlApplicationEngine;
class QScreen;
class ShelfModel;
class ThumbnailImageProvider;

class ShelfController : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool shelfVisible READ shelfVisible NOTIFY shelfVisibleChanged)
  Q_PROPERTY(int shelfCount READ shelfCount NOTIFY shelfCountChanged)
  Q_PROPERTY(int totalItemCount READ totalItemCount NOTIFY totalItemCountChanged)
  Q_PROPERTY(bool triggersPaused READ triggersPaused WRITE setTriggersPaused NOTIFY triggersPausedChanged)

public:
  explicit ShelfController(AppSettings *settings, ShelfModel *model, QObject *parent = nullptr);
  ~ShelfController() override;

  void setQmlEngine(QQmlApplicationEngine *engine);
  void setQmlEngineFactory(std::function<QQmlApplicationEngine *()> factory);
  void setThumbnailProvider(ThumbnailImageProvider *provider);
  void setSessionStateDir(const QString &dirPath);

  void attachShelfWindow(QQuickWindow *window);
  void attachEdgeWindow(QQuickWindow *window);
  void attachSettingsWindow(QQuickWindow *window);
  bool ensurePrimaryShelfWindow();
  bool ensureEdgeWindow();
  bool ensureSettingsWindow();
  void syncEdgeWindow();

  bool shelfVisible() const;
  int shelfCount() const;
  int totalItemCount() const;
  bool triggersPaused() const { return m_triggersPaused; }
  Q_INVOKABLE void setTriggersPaused(bool paused);
  Q_INVOKABLE void toggleTriggersPaused();
  QMargins currentMargins(int shelfId = 0) const;
  bool hasCustomPosition(int shelfId = 0) const;
  QString shelfTitle(int shelfId = 0) const;
  QVector<int> shelfIds() const;
  bool isShelfVisible(int shelfId = 0) const;
  bool isShelfPinned(int shelfId = 0) const;
  ShelfModel *modelForShelf(int shelfId = 0) const;

  Q_INVOKABLE int createShelf(const QString &title = QString(), int sourceShelfId = 0);
  Q_INVOKABLE void closeShelf(int shelfId);
  Q_INVOKABLE void setShelfTitle(int shelfId, const QString &title);
  Q_INVOKABLE void setShelfPinned(int shelfId, bool pinned);

  Q_INVOKABLE void summonAt(int globalX, int globalY, bool activate = false);
  Q_INVOKABLE void updateCursorPos(int globalX, int globalY);
  Q_INVOKABLE void summonAtEdge(int localX, int localY);
  Q_INVOKABLE void showShelf(bool activate = true);
  Q_INVOKABLE void showShelfFor(int shelfId, bool activate = true);
  Q_INVOKABLE void hideShelf();
  Q_INVOKABLE void hideShelfFor(int shelfId);
  Q_INVOKABLE void toggleShelf();
  Q_INVOKABLE void toggleShelfFor(int shelfId);

  Q_INVOKABLE void beginWindowDragFor(int shelfId);
  Q_INVOKABLE void moveByFor(int shelfId, int dx, int dy);
  Q_INVOKABLE void endWindowDragFor(int shelfId);

  Q_INVOKABLE void openSettings();
  Q_INVOKABLE void updateBlurMask();
  Q_INVOKABLE void saveSession();
  Q_INVOKABLE void restoreSession();
  Q_INVOKABLE void clearSavedSession();

  static QMargins clampToScreen(const QPoint &cursorGlobalPos,
                                const QSize &shelfSize,
                                const QRect &screenAvailableGeom,
                                int padding = 12);

Q_SIGNALS:
  void shelfVisibleChanged();
  void shelfCountChanged();
  void totalItemCountChanged();
  void triggersPausedChanged();

private:
  struct ShelfSlot {
    int id = 0;
    bool isSecondary = false;
    bool pinned = false;
    QString title;
    QPointer<QQuickWindow> window;
    bool ownsWindow = false;
    ShelfModel *model = nullptr;
    ActionEngine *actions = nullptr;
    bool ownsModelAndActions = false;
    QMargins currentMargins{48, 48, 0, 0};
    QPointer<QScreen> currentScreen;
    bool hasCustomPosition = false;
    bool moveCommitPending = false;
    bool wasVisibleBeforeToggle = false;
    QTimer moveCommitFallbackTimer;
  };

  ShelfSlot *findShelf(int shelfId) const;
  ShelfSlot *ensurePrimarySlot();
  QQmlApplicationEngine *ensureQmlEngine();
  void scheduleQmlMemoryTrim();
  void wireShelfWindow(ShelfSlot *slot, QQuickWindow *window);
  void configureShelfSurface(ShelfSlot *slot);
  void configureEdgeSurface();
  void applyShelfMargins(ShelfSlot *slot, const QMargins &margins, QScreen *screen);
  void updateBlurMaskFor(ShelfSlot *slot);
  void showSlotAt(ShelfSlot *slot, const QMargins &margins, QScreen *screen, bool activate);
  void scheduleSessionSave();
  QString resolvedSessionStateDir() const;
  static bool isWayland();

  AppSettings *m_settings = nullptr;
  ShelfModel *m_primaryModel = nullptr;
  QQmlApplicationEngine *m_qmlEngine = nullptr;
  std::function<QQmlApplicationEngine *()> m_qmlEngineFactory;
  ThumbnailImageProvider *m_thumbnailProvider = nullptr;
  std::vector<std::unique_ptr<ShelfSlot>> m_shelves;
  int m_nextShelfId = 1;

  QPointer<QQuickWindow> m_edgeWindow;
  bool m_ownsEdgeWindow = false;
  QPointer<QQuickWindow> m_settingsWindow;
  bool m_ownsSettingsWindow = false;
  QPoint m_lastCursorPos;
  bool m_hasCursorPos = false;
  QString m_sessionStateDir;
  QTimer m_sessionSaveTimer;
  QTimer m_qmlTrimTimer;
  bool m_restoringSession = false;
  bool m_triggersPaused = false;
};
