#include "TrayManager.h"

#include "ActionEngine.h"
#include "ShelfController.h"
#include "ShelfModel.h"

#include <KLocalizedString>
#include <KStatusNotifierItem>

#include <QAction>
#include <QMenu>

TrayManager::TrayManager(ShelfController *controller,
                         ShelfModel *model,
                         ActionEngine *actions,
                         QObject *parent)
  : QObject(parent)
  , m_controller(controller)
  , m_model(model)
  , m_actions(actions)
  , m_sni(new KStatusNotifierItem(QStringLiteral("org.kde.kdropshelf"), this))
{
  m_sni->setCategory(KStatusNotifierItem::ApplicationStatus);
  m_sni->setStatus(KStatusNotifierItem::Active);
  m_sni->setIconByName(QStringLiteral("folder-drag-accept"));
  m_sni->setTitle(QStringLiteral("KDropShelf"));
  m_sni->setStandardActionsEnabled(true);

  connect(m_sni, &KStatusNotifierItem::activateRequested, this, [this](bool, const QPoint &) {
    if (m_controller) {
      m_controller->toggleShelf();
    }
  });

  auto *menu = new QMenu();
  QAction *toggleAct = menu->addAction(QIcon::fromTheme(QStringLiteral("view-list-icons")),
                                       i18n("Toggle Shelf"));
  connect(toggleAct, &QAction::triggered, this, [this]() {
    if (m_controller) {
      m_controller->toggleShelf();
    }
  });

  QAction *newShelfAct = menu->addAction(QIcon::fromTheme(QStringLiteral("list-add")),
                                         i18n("New Shelf"));
  connect(newShelfAct, &QAction::triggered, this, [this]() {
    if (m_controller) {
      m_controller->createShelf();
    }
  });

  QAction *pasteAct = menu->addAction(QIcon::fromTheme(QStringLiteral("edit-paste")),
                                      i18n("Paste from Clipboard"));
  connect(pasteAct, &QAction::triggered, this, [this]() {
    if (m_actions) {
      m_actions->pasteClipboard();
    }
    if (m_controller) {
      m_controller->showShelf();
    }
  });

  QAction *clearAct = menu->addAction(QIcon::fromTheme(QStringLiteral("edit-clear-all")),
                                      i18n("Clear Shelf"));
  connect(clearAct, &QAction::triggered, this, [this]() {
    if (m_model) {
      m_model->clear();
    }
  });

  menu->addSeparator();

  QAction *settingsAct = menu->addAction(QIcon::fromTheme(QStringLiteral("configure")),
                                         i18n("Settings..."));
  connect(settingsAct, &QAction::triggered, this, [this]() {
    if (m_controller) {
      m_controller->openSettings();
    }
  });

  m_sni->setContextMenu(menu);

  if (m_model) {
    connect(m_model, &ShelfModel::countChanged, this, &TrayManager::updateToolTip);
  }
  if (m_controller) {
    connect(m_controller, &ShelfController::shelfCountChanged, this, &TrayManager::updateToolTip);
    connect(m_controller, &ShelfController::totalItemCountChanged, this, &TrayManager::updateToolTip);
  }
  updateToolTip();
}

void TrayManager::updateToolTip() {
  const int shelves = m_controller ? m_controller->shelfCount() : 1;
  const int totalCount = m_controller ? m_controller->totalItemCount() : (m_model ? m_model->count() : 0);
  if (totalCount == 0 && shelves <= 1) {
    m_sni->setToolTip(
      QStringLiteral("folder-drag-accept"),
      QStringLiteral("KDropShelf"),
      i18n("Shelf is empty — click to toggle")
    );
  } else if (shelves > 1) {
    m_sni->setToolTip(
      QStringLiteral("folder-drag-accept"),
      QStringLiteral("KDropShelf"),
      i18np("%1 item staged across %2 shelves", "%1 items staged across %2 shelves", totalCount, shelves)
    );
  } else {
    m_sni->setToolTip(
      QStringLiteral("folder-drag-accept"),
      QStringLiteral("KDropShelf"),
      i18np("%1 item staged (%2)", "%1 items staged (%2)", totalCount, m_model->formattedTotalSize())
    );
  }
}
