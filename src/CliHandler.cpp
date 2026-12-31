#include "CliHandler.h"

#include "DBusService.h"

#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace CliHandler {

bool isSubcommand(const QString &arg) {
  static const QStringList kCmds = {
    QStringLiteral("toggle"),
    QStringLiteral("show"),
    QStringLiteral("hide"),
    QStringLiteral("add"),
    QStringLiteral("add-text"),
    QStringLiteral("list"),
    QStringLiteral("remove"),
    QStringLiteral("clear"),
    QStringLiteral("undo"),
    QStringLiteral("pin"),
    QStringLiteral("pause"),
    QStringLiteral("shelves"),
    QStringLiteral("status"),
    QStringLiteral("new-shelf"),
    QStringLiteral("reload-config"),
  };
  return kCmds.contains(arg);
}

int runControlSubcommand(const QStringList &positional,
                         int shelfId,
                         bool asJson,
                         const QDBusConnection &bus,
                         QTextStream &out,
                         QTextStream &err) {
  if (positional.isEmpty()) {
    err << "kdropshelf: missing subcommand\n";
    return 1;
  }

  if (!bus.isConnected()
      || !bus.interface()
      || !bus.interface()->isServiceRegistered(QString::fromLatin1(DBusService::ServiceName))) {
    err << "kdropshelf: not running or IPC is disabled\n";
    return 1;
  }

  QDBusInterface iface(
    QString::fromLatin1(DBusService::ServiceName),
    QString::fromLatin1(ControlDBusService::ObjectPath),
    QString::fromLatin1(ControlDBusService::InterfaceName),
    bus
  );
  if (!iface.isValid()) {
    err << "kdropshelf: control D-Bus interface unavailable\n";
    return 1;
  }

  const QString cmd = positional.at(0);
  const QStringList args = positional.mid(1);

  if (cmd == QStringLiteral("toggle")) {
    iface.call(QStringLiteral("Toggle"), shelfId);
  } else if (cmd == QStringLiteral("show")) {
    iface.call(QStringLiteral("Show"), shelfId);
  } else if (cmd == QStringLiteral("hide")) {
    iface.call(QStringLiteral("Hide"), shelfId);
  } else if (cmd == QStringLiteral("add")) {
    if (args.isEmpty()) {
      err << "Usage: kdropshelf add <uri...> [--shelf <id>]\n";
      return 1;
    }
    const QDBusReply<int> reply = iface.call(QStringLiteral("AddUris"), shelfId, args);
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
  } else if (cmd == QStringLiteral("add-text")) {
    if (args.isEmpty()) {
      err << "Usage: kdropshelf add-text <text> [--shelf <id>]\n";
      return 1;
    }
    const QDBusReply<bool> reply = iface.call(QStringLiteral("AddText"), shelfId, args.join(QLatin1Char(' ')));
    if (!reply.isValid() || !reply.value()) {
      err << "kdropshelf: failed to add text\n";
      return 1;
    }
  } else if (cmd == QStringLiteral("list")) {
    const QDBusReply<QString> reply = iface.call(QStringLiteral("ListItemsJson"), shelfId);
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
    if (asJson) {
      out << reply.value() << '\n';
    } else {
      const QJsonArray arr = QJsonDocument::fromJson(reply.value().toUtf8()).array();
      for (const QJsonValue &val : arr) {
        const QJsonObject obj = val.toObject();
        out << obj.value(QStringLiteral("index")).toInt() << '\t'
            << obj.value(QStringLiteral("id")).toString() << '\t'
            << obj.value(QStringLiteral("kind")).toString() << '\t'
            << obj.value(QStringLiteral("name")).toString() << '\n';
      }
    }
  } else if (cmd == QStringLiteral("remove")) {
    if (args.isEmpty()) {
      err << "Usage: kdropshelf remove <index|id> [--shelf <id>]\n";
      return 1;
    }
    bool isIndex = false;
    const int idx = args.at(0).toInt(&isIndex);
    const QDBusReply<bool> reply = isIndex
      ? iface.call(QStringLiteral("RemoveAt"), shelfId, idx)
      : iface.call(QStringLiteral("RemoveById"), shelfId, args.at(0));
    if (!reply.isValid() || !reply.value()) {
      err << "kdropshelf: item not found\n";
      return 1;
    }
  } else if (cmd == QStringLiteral("clear")) {
    iface.call(QStringLiteral("Clear"), shelfId);
  } else if (cmd == QStringLiteral("undo")) {
    const QDBusReply<bool> reply = iface.call(QStringLiteral("Undo"), shelfId);
    if (!reply.isValid() || !reply.value()) {
      err << "kdropshelf: nothing to undo\n";
      return 1;
    }
  } else if (cmd == QStringLiteral("pin")) {
    bool pinned = true;
    if (!args.isEmpty()) {
      const QString v = args.at(0).toLower();
      if (v == QStringLiteral("off") || v == QStringLiteral("false") || v == QStringLiteral("0")) {
        pinned = false;
      } else if (v != QStringLiteral("on") && v != QStringLiteral("true") && v != QStringLiteral("1")) {
        err << "Usage: kdropshelf pin [on|off] [--shelf <id>]\n";
        return 1;
      }
    }
    iface.call(QStringLiteral("SetPinned"), shelfId, pinned);
  } else if (cmd == QStringLiteral("pause")) {
    if (args.isEmpty() || args.at(0).toLower() == QStringLiteral("toggle")) {
      iface.call(QStringLiteral("ToggleTriggersPaused"));
    } else {
      const QString v = args.at(0).toLower();
      if (v == QStringLiteral("on") || v == QStringLiteral("true") || v == QStringLiteral("1")) {
        iface.call(QStringLiteral("SetTriggersPaused"), true);
      } else if (v == QStringLiteral("off") || v == QStringLiteral("false") || v == QStringLiteral("0")) {
        iface.call(QStringLiteral("SetTriggersPaused"), false);
      } else {
        err << "Usage: kdropshelf pause [on|off|toggle]\n";
        return 1;
      }
    }
  } else if (cmd == QStringLiteral("shelves")) {
    const QDBusReply<QString> reply = iface.call(QStringLiteral("ListShelvesJson"));
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
    if (asJson) {
      out << reply.value() << '\n';
    } else {
      const QJsonArray arr = QJsonDocument::fromJson(reply.value().toUtf8()).array();
      for (const QJsonValue &val : arr) {
        const QJsonObject obj = val.toObject();
        out << obj.value(QStringLiteral("id")).toInt() << '\t'
            << obj.value(QStringLiteral("title")).toString()
            << " (" << obj.value(QStringLiteral("itemCount")).toInt() << " items"
            << (obj.value(QStringLiteral("visible")).toBool() ? ", visible" : "")
            << (obj.value(QStringLiteral("pinned")).toBool() ? ", pinned" : "")
            << ")\n";
      }
    }
  } else if (cmd == QStringLiteral("status")) {
    const QDBusReply<QString> reply = iface.call(QStringLiteral("StatusJson"));
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
    if (asJson) {
      out << reply.value() << '\n';
    } else {
      const QJsonObject obj = QJsonDocument::fromJson(reply.value().toUtf8()).object();
      out << "visible: " << (obj.value(QStringLiteral("visible")).toBool() ? "yes" : "no") << '\n'
          << "shelves: " << obj.value(QStringLiteral("shelfCount")).toInt() << '\n'
          << "items: " << obj.value(QStringLiteral("itemCount")).toInt() << '\n'
          << "triggersPaused: " << (obj.value(QStringLiteral("triggersPaused")).toBool() ? "yes" : "no") << '\n'
          << "ipcEnabled: " << (obj.value(QStringLiteral("ipcEnabled")).toBool() ? "yes" : "no") << '\n';
    }
  } else if (cmd == QStringLiteral("new-shelf")) {
    const QDBusReply<int> reply = iface.call(QStringLiteral("NewShelf"), args.join(QLatin1Char(' ')));
    if (!reply.isValid()) {
      err << "kdropshelf: " << reply.error().message() << '\n';
      return 1;
    }
    out << reply.value() << '\n';
  } else if (cmd == QStringLiteral("reload-config")) {
    iface.call(QStringLiteral("ReloadConfig"));
  } else {
    err << "kdropshelf: unknown subcommand '" << cmd << "'\n";
    return 1;
  }

  return 0;
}

int runControlSubcommand(const QStringList &positional, int shelfId, bool asJson) {
  QTextStream out(stdout);
  QTextStream err(stderr);
  return runControlSubcommand(positional, shelfId, asJson, QDBusConnection::sessionBus(), out, err);
}

} // namespace CliHandler
