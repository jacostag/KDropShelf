#include "DBusService.h"

#include "ActionEngine.h"
#include "AppSettings.h"
#include "ShelfController.h"
#include "ShelfModel.h"

#include <QDBusConnection>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

DBusService::DBusService(ShelfController *controller,
                         ShelfModel *model,
                         ActionEngine *actions,
                         QObject *parent)
  : QDBusAbstractAdaptor(parent)
  , m_controller(controller)
  , m_model(model)
  , m_actions(actions)
{
}

bool DBusService::registerOnSessionBus() {
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    return false;
  }
  if (!bus.registerService(QString::fromLatin1(ServiceName))) {
    return false;
  }
  return bus.registerObject(QString::fromLatin1(ObjectPath), parent(), QDBusConnection::ExportAdaptors);
}

void DBusService::unregisterFromSessionBus() {
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    return;
  }
  bus.unregisterObject(QString::fromLatin1(ObjectPath));
  bus.unregisterService(QString::fromLatin1(ServiceName));
}

void DBusService::SummonAt(int x, int y) {
  if (m_controller && !m_controller->triggersPaused()) {
    m_controller->summonAt(x, y, false);
  }
}

void DBusService::UpdateCursorPos(int x, int y) {
  if (m_controller) {
    m_controller->updateCursorPos(x, y);
  }
}

void DBusService::Toggle() {
  if (m_controller) {
    m_controller->toggleShelf();
  }
}

void DBusService::Show() {
  if (m_controller) {
    m_controller->showShelf();
  }
}

void DBusService::Hide() {
  if (m_controller) {
    m_controller->hideShelf();
  }
}

void DBusService::AddUris(const QStringList &uris) {
  if (m_model) {
    m_model->addUriStrings(uris);
  }
  if (m_controller) {
    m_controller->showShelf();
  }
}

void DBusService::AddText(const QString &text) {
  if (m_model && !text.isEmpty()) {
    m_model->addText(text);
  }
  if (m_controller) {
    m_controller->showShelf();
  }
}

QString DBusService::StatusJson() const {
  QJsonObject obj;
  obj.insert(QStringLiteral("itemCount"), m_controller ? m_controller->totalItemCount() : (m_model ? m_model->count() : 0));
  obj.insert(QStringLiteral("shelfCount"), m_controller ? m_controller->shelfCount() : 1);
  obj.insert(QStringLiteral("triggersPaused"), m_controller ? m_controller->triggersPaused() : false);
  return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void DBusService::Clear() {
  if (m_model) {
    m_model->clear();
  }
}

void DBusService::PasteClipboard() {
  if (m_actions) {
    m_actions->pasteClipboard(false);
  }
  if (m_controller) {
    m_controller->showShelf();
  }
}

void DBusService::NewShelf(const QString &title) {
  if (m_controller) {
    m_controller->createShelf(title);
  }
}

void DBusService::OpenSettings() {
  if (m_controller) {
    m_controller->openSettings();
  }
}

ControlDBusService::ControlDBusService(ShelfController *controller,
                                       AppSettings *settings,
                                       QObject *parent)
  : QDBusAbstractAdaptor(parent)
  , m_controller(controller)
  , m_settings(settings)
{
}

bool ControlDBusService::registerOnSessionBus() {
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    return false;
  }
  return bus.registerObject(QString::fromLatin1(ObjectPath), parent(), QDBusConnection::ExportAdaptors);
}

void ControlDBusService::unregisterFromSessionBus() {
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) {
    return;
  }
  bus.unregisterObject(QString::fromLatin1(ObjectPath));
}

void ControlDBusService::Show(int shelfId) {
  if (m_controller) {
    m_controller->showShelfFor(shelfId);
  }
}

void ControlDBusService::Hide(int shelfId) {
  if (m_controller) {
    m_controller->hideShelfFor(shelfId);
  }
}

void ControlDBusService::Toggle(int shelfId) {
  if (m_controller) {
    m_controller->toggleShelfFor(shelfId);
  }
}

int ControlDBusService::NewShelf(const QString &title) {
  return m_controller ? m_controller->createShelf(title) : -1;
}

int ControlDBusService::AddUris(int shelfId, const QStringList &uris) {
  ShelfModel *model = m_controller ? m_controller->modelForShelf(shelfId) : nullptr;
  if (!model) {
    return 0;
  }
  const int added = model->addUriStrings(uris);
  if (added > 0) {
    m_controller->showShelfFor(shelfId);
  }
  return added;
}

bool ControlDBusService::AddText(int shelfId, const QString &text) {
  ShelfModel *model = m_controller ? m_controller->modelForShelf(shelfId) : nullptr;
  if (!model || text.isEmpty()) {
    return false;
  }
  const bool added = model->addText(text);
  if (added) {
    m_controller->showShelfFor(shelfId);
  }
  return added;
}

QString ControlDBusService::ListItemsJson(int shelfId) const {
  QJsonArray arr;
  ShelfModel *model = m_controller ? m_controller->modelForShelf(shelfId) : nullptr;
  if (model) {
    const auto &items = model->items();
    for (int i = 0; i < items.size(); ++i) {
      const ShelfItem &it = items.at(i);
      QJsonObject obj;
      obj.insert(QStringLiteral("index"), i);
      obj.insert(QStringLiteral("id"), it.id);
      obj.insert(QStringLiteral("name"), it.name);
      obj.insert(QStringLiteral("kind"), it.kind);
      obj.insert(QStringLiteral("path"), it.localPath);
      obj.insert(QStringLiteral("url"), it.url.toString());
      obj.insert(QStringLiteral("sizeBytes"), it.sizeBytes);
      arr.append(obj);
    }
  }
  return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QString ControlDBusService::ListShelvesJson() const {
  QJsonArray arr;
  if (m_controller) {
    const QVector<int> ids = m_controller->shelfIds();
    for (int id : ids) {
      ShelfModel *model = m_controller->modelForShelf(id);
      QJsonObject obj;
      obj.insert(QStringLiteral("id"), id);
      obj.insert(QStringLiteral("title"), m_controller->shelfTitle(id));
      obj.insert(QStringLiteral("visible"), m_controller->isShelfVisible(id));
      obj.insert(QStringLiteral("pinned"), m_controller->isShelfPinned(id));
      obj.insert(QStringLiteral("itemCount"), model ? model->count() : 0);
      arr.append(obj);
    }
  }
  return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

bool ControlDBusService::RemoveAt(int shelfId, int index) {
  ShelfModel *model = m_controller ? m_controller->modelForShelf(shelfId) : nullptr;
  if (!model || index < 0 || index >= model->count()) {
    return false;
  }
  model->removeAt(index);
  return true;
}

bool ControlDBusService::RemoveById(int shelfId, const QString &id) {
  ShelfModel *model = m_controller ? m_controller->modelForShelf(shelfId) : nullptr;
  if (!model || id.isEmpty()) {
    return false;
  }
  const auto &items = model->items();
  for (int i = 0; i < items.size(); ++i) {
    if (items.at(i).id == id) {
      model->removeAt(i);
      return true;
    }
  }
  return false;
}

void ControlDBusService::Clear(int shelfId) {
  if (ShelfModel *model = m_controller ? m_controller->modelForShelf(shelfId) : nullptr) {
    model->clear();
  }
}

bool ControlDBusService::Undo(int shelfId) {
  ShelfModel *model = m_controller ? m_controller->modelForShelf(shelfId) : nullptr;
  return model && model->undoLastRemoval();
}

void ControlDBusService::SetPinned(int shelfId, bool pinned) {
  if (m_controller) {
    m_controller->setShelfPinned(shelfId, pinned);
  }
}

void ControlDBusService::SetTriggersPaused(bool paused) {
  if (m_controller) {
    m_controller->setTriggersPaused(paused);
  }
}

void ControlDBusService::ToggleTriggersPaused() {
  if (m_controller) {
    m_controller->toggleTriggersPaused();
  }
}

void ControlDBusService::ReloadConfig() {
  if (m_settings) {
    m_settings->reload();
  }
}

QString ControlDBusService::StatusJson() const {
  QJsonObject obj;
  obj.insert(QStringLiteral("visible"), m_controller ? m_controller->shelfVisible() : false);
  obj.insert(QStringLiteral("itemCount"), m_controller ? m_controller->totalItemCount() : 0);
  obj.insert(QStringLiteral("shelfCount"), m_controller ? m_controller->shelfCount() : 0);
  obj.insert(QStringLiteral("triggersPaused"), m_controller ? m_controller->triggersPaused() : false);
  obj.insert(QStringLiteral("ipcEnabled"), m_settings ? m_settings->enableIpc() : true);
  return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}
