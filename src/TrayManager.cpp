#include "TrayManager.h"

#include "ActionEngine.h"
#include "ShelfController.h"
#include "ShelfModel.h"

#include <KLocalizedString>
#include <KStatusNotifierItem>

#include <QAction>
#include <QGuiApplication>
#include <QIcon>
#include <QMenu>
#include <QPalette>
#include <QStyleHints>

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
  m_sni->setTitle(QStringLiteral("KDropShelf"));
  m_sni->setStandardActionsEnabled(true);

  // Left-click toggles triggers enabled/disabled
  connect(m_sni, &KStatusNotifierItem::activateRequested, this, [this](bool, const QPoint &) {
    if (m_controller) {
      m_controller->toggleTriggersPaused();
    }
  });

  // Middle-click toggles the floating shelf window
  connect(m_sni, &KStatusNotifierItem::secondaryActivateRequested, this, [this](const QPoint &) {
    if (m_controller) {
      m_controller->toggleShelf();
    }
  });

  auto *menu = new QMenu();
  m_toggleTriggersAct = menu->addAction(QIcon::fromTheme(QStringLiteral("media-playback-pause")),
                                        i18n("Disable Triggers Temporarily"));
  connect(m_toggleTriggersAct, &QAction::triggered, this, [this]() {
    if (m_controller) {
      m_controller->toggleTriggersPaused();
    }
  });

  menu->addSeparator();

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
    connect(m_model, &ShelfModel::countChanged, this, &TrayManager::updateTrayAppearance);
  }
  if (m_controller) {
    connect(m_controller, &ShelfController::triggersPausedChanged, this, &TrayManager::updateTrayAppearance);
    connect(m_controller, &ShelfController::shelfCountChanged, this, &TrayManager::updateTrayAppearance);
    connect(m_controller, &ShelfController::totalItemCountChanged, this, &TrayManager::updateTrayAppearance);
  }
  if (QGuiApplication *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
    connect(app->styleHints(), &QStyleHints::colorSchemeChanged, this, &TrayManager::updateTrayAppearance);
  }
  updateTrayAppearance();
}

void TrayManager::updateTrayAppearance() {
  const int shelves = m_controller ? m_controller->shelfCount() : 1;
  const int totalCount = m_controller ? m_controller->totalItemCount() : (m_model ? m_model->count() : 0);
  const bool triggersPaused = m_controller && m_controller->triggersPaused();

  if (m_toggleTriggersAct) {
    if (triggersPaused) {
      m_toggleTriggersAct->setText(i18n("Enable Triggers"));
      m_toggleTriggersAct->setIcon(QIcon::fromTheme(QStringLiteral("media-playback-start")));
    } else {
      m_toggleTriggersAct->setText(i18n("Disable Triggers Temporarily"));
      m_toggleTriggersAct->setIcon(QIcon::fromTheme(QStringLiteral("media-playback-pause")));
    }
  }

  // Tray icon reflects enabled vs temporarily disabled state regardless of shelf visibility.
  const QString iconName = triggersPaused
                             ? QStringLiteral("kdropshelf-tray-idle")
                             : QStringLiteral("kdropshelf-tray-active");

  if (QIcon::hasThemeIcon(iconName)) {
    m_sni->setIconByName(iconName);
  } else {
    bool isDark = false;
    if (const auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
      const Qt::ColorScheme scheme = app->styleHints()->colorScheme();
      if (scheme == Qt::ColorScheme::Dark) {
        isDark = true;
      } else if (scheme == Qt::ColorScheme::Unknown) {
        isDark = app->palette().color(QPalette::Window).lightness() < 128;
      }
    }
    const QString themeFolder = isDark ? QStringLiteral("breeze-dark") : QStringLiteral("breeze");
    const QString qrcPath = QStringLiteral(":/icons/%1/status/22/%2.svg").arg(themeFolder, iconName);
    m_sni->setIconByPixmap(QIcon(qrcPath));
  }

  if (triggersPaused) {
    const QString subtitle = (totalCount > 0)
                               ? i18np("Triggers disabled (%1 item staged) — left-click to enable",
                                       "Triggers disabled (%1 items staged) — left-click to enable",
                                       totalCount)
                               : i18n("Triggers temporarily disabled — left-click to enable");
    m_sni->setToolTip(iconName, i18n("KDropShelf (Disabled)"), subtitle);
  } else if (totalCount == 0 && shelves <= 1) {
    m_sni->setToolTip(
      iconName,
      QStringLiteral("KDropShelf"),
      i18n("Triggers enabled — left-click to disable • middle-click to toggle shelf")
    );
  } else if (shelves > 1) {
    m_sni->setToolTip(
      iconName,
      QStringLiteral("KDropShelf"),
      i18np("%1 item staged across %2 shelves — left-click to disable triggers",
            "%1 items staged across %2 shelves — left-click to disable triggers",
            totalCount, shelves)
    );
  } else {
    m_sni->setToolTip(
      iconName,
      QStringLiteral("KDropShelf"),
      i18np("%1 item staged (%2) — left-click to disable triggers",
            "%1 items staged (%2) — left-click to disable triggers",
            totalCount, m_model->formattedTotalSize())
    );
  }
}
