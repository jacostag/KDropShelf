#pragma once

#include <QObject>

class ActionEngine;
class KStatusNotifierItem;
class QAction;
class ShelfController;
class ShelfModel;

class TrayManager : public QObject {
  Q_OBJECT

public:
  explicit TrayManager(ShelfController *controller,
                       ShelfModel *model,
                       ActionEngine *actions,
                       QObject *parent = nullptr);

private:
  void updateTrayAppearance();

  ShelfController *m_controller = nullptr;
  ShelfModel *m_model = nullptr;
  ActionEngine *m_actions = nullptr;
  KStatusNotifierItem *m_sni = nullptr;
  QAction *m_toggleTriggersAct = nullptr;
};
