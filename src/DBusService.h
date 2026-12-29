#pragma once

#include <QDBusAbstractAdaptor>
#include <QStringList>

class ActionEngine;
class AppSettings;
class ShelfController;
class ShelfModel;

class DBusService : public QDBusAbstractAdaptor {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.kde.kdropshelf.Shelf")

public:
  static constexpr const char *ServiceName = "org.kde.kdropshelf";
  static constexpr const char *ObjectPath = "/Shelf";
  static constexpr const char *InterfaceName = "org.kde.kdropshelf.Shelf";

  explicit DBusService(ShelfController *controller,
                       ShelfModel *model,
                       ActionEngine *actions,
                       QObject *parent = nullptr);

  bool registerOnSessionBus();
  void unregisterFromSessionBus();

public Q_SLOTS:
  void SummonAt(int x, int y);
  void UpdateCursorPos(int x, int y);
  void Toggle();
  void Show();
  void Hide();
  void AddUris(const QStringList &uris);
  void AddText(const QString &text);
  QString StatusJson() const;
  void Clear();
  void PasteClipboard();
  void NewShelf(const QString &title);
  void OpenSettings();

private:
  ShelfController *m_controller = nullptr;
  ShelfModel *m_model = nullptr;
  ActionEngine *m_actions = nullptr;
};

class ControlDBusService : public QDBusAbstractAdaptor {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.kde.kdropshelf.Control")

public:
  static constexpr const char *ObjectPath = "/Control";
  static constexpr const char *InterfaceName = "org.kde.kdropshelf.Control";

  explicit ControlDBusService(ShelfController *controller,
                              AppSettings *settings,
                              QObject *parent = nullptr);

  bool registerOnSessionBus();
  void unregisterFromSessionBus();

public Q_SLOTS:
  void Show(int shelfId);
  void Hide(int shelfId);
  void Toggle(int shelfId);
  int NewShelf(const QString &title);
  int AddUris(int shelfId, const QStringList &uris);
  bool AddText(int shelfId, const QString &text);
  QString ListItemsJson(int shelfId) const;
  QString ListShelvesJson() const;
  bool RemoveAt(int shelfId, int index);
  bool RemoveById(int shelfId, const QString &id);
  void Clear(int shelfId);
  bool Undo(int shelfId);
  void SetPinned(int shelfId, bool pinned);
  void SetTriggersPaused(bool paused);
  void ToggleTriggersPaused();
  void ReloadConfig();
  QString StatusJson() const;

private:
  ShelfController *m_controller = nullptr;
  AppSettings *m_settings = nullptr;
};
