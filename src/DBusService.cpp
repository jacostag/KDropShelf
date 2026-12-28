#include "DBusService.h"

#include "ActionEngine.h"
#include "ShelfController.h"
#include "ShelfModel.h"

#include <QDBusConnection>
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
