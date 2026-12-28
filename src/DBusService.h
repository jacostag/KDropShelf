#pragma once

#include <QDBusAbstractAdaptor>
#include <QStringList>

class ActionEngine;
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
