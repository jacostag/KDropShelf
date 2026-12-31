#pragma once

#include <QDBusConnection>
#include <QString>
#include <QStringList>
#include <QTextStream>

namespace CliHandler {

bool isSubcommand(const QString &arg);

int runControlSubcommand(const QStringList &positional,
                         int shelfId,
                         bool asJson,
                         const QDBusConnection &bus,
                         QTextStream &out,
                         QTextStream &err);

int runControlSubcommand(const QStringList &positional,
                         int shelfId,
                         bool asJson);

} // namespace CliHandler
