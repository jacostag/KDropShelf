#include "ActionEngine.h"

#include "AppSettings.h"
#include "ShelfModel.h"

#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QVariantMap>

QString ActionEngine::expandCommandTemplate(const QString &cmdTemplate, const QStringList &quotedPaths) {
  if (quotedPaths.isEmpty()) {
    return cmdTemplate;
  }
  const QString allQuoted = quotedPaths.join(QLatin1Char(' '));
  const QString firstQuoted = quotedPaths.first();
  QString out;
  out.reserve(cmdTemplate.size() + allQuoted.size());
  for (qsizetype i = 0; i < cmdTemplate.size(); ++i) {
    if (cmdTemplate.at(i) == QLatin1Char('%') && i + 1 < cmdTemplate.size()) {
      const QChar next = cmdTemplate.at(i + 1);
      if (next == QLatin1Char('F')) {
        out.append(allQuoted);
        ++i;
        continue;
      }
      if (next == QLatin1Char('f')) {
        out.append(firstQuoted);
        ++i;
        continue;
      }
    }
    out.append(cmdTemplate.at(i));
  }
  return out;
}

bool ActionEngine::customActionMatchesShelf(const QString &actionId) const {
  if (!m_settings || !m_model) {
    return true;
  }
  const QVariantMap entry = m_settings->customActionById(actionId);
  if (entry.isEmpty()) {
    return false;
  }
  const QString pattern = entry.value(QStringLiteral("matchRegex")).toString().trimmed();
  if (pattern.isEmpty()) {
    return true;
  }
  const QRegularExpression re(pattern);
  if (!re.isValid()) {
    return false;
  }
  for (const ShelfItem &item : m_model->items()) {
    const QString target = item.name + QLatin1Char(' ') + item.mimeType + QLatin1Char(' ') + item.localPath;
    if (re.match(target).hasMatch()) {
      return true;
    }
  }
  return false;
}

QVariantMap ActionEngine::testCustomAction(const QString &matchRegex,
                                           const QString &command,
                                           const QString &samplePath) const {
  QVariantMap res;
  const QString trimmedSample = samplePath.trimmed();
  const QString trimmedRegex = matchRegex.trimmed();
  if (trimmedRegex.isEmpty()) {
    res.insert(QStringLiteral("regexValid"), true);
    res.insert(QStringLiteral("regexMatched"), true);
  } else {
    const QRegularExpression re(trimmedRegex);
    res.insert(QStringLiteral("regexValid"), re.isValid());
    res.insert(QStringLiteral("regexMatched"), re.isValid() && re.match(trimmedSample).hasMatch());
  }

  const QString cmdTemplate = command.trimmed();
  if (cmdTemplate.isEmpty()) {
    res.insert(QStringLiteral("ok"), false);
    res.insert(QStringLiteral("stdout"), QString());
    res.insert(QStringLiteral("stderr"), QStringLiteral("Command is empty"));
    return res;
  }

  const QStringList paths = trimmedSample.isEmpty() ? QStringList{} : QStringList{trimmedSample};
  QStringList quotedPaths;
  for (const QString &p : paths) {
    quotedPaths.push_back(shellQuote(p));
  }
  const QString expanded = expandCommandTemplate(cmdTemplate, quotedPaths);

  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("KDROPSHELF_FILE"), paths.isEmpty() ? QString() : paths.first());
  env.insert(QStringLiteral("KDROPSHELF_FILES"), paths.join(QLatin1Char('\n')));
  proc.setProcessEnvironment(env);
  proc.start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), expanded});
  if (!proc.waitForFinished(2000)) {
    proc.kill();
    res.insert(QStringLiteral("ok"), false);
    res.insert(QStringLiteral("stdout"), QString());
    res.insert(QStringLiteral("stderr"), QStringLiteral("Timed out after 2s"));
    return res;
  }
  const int code = proc.exitCode();
  const bool ok = (proc.exitStatus() == QProcess::NormalExit && code == 0);
  res.insert(QStringLiteral("ok"), ok);
  res.insert(QStringLiteral("exitCode"), code);
  res.insert(QStringLiteral("stdout"), QString::fromUtf8(proc.readAllStandardOutput()).trimmed());
  res.insert(QStringLiteral("stderr"), QString::fromUtf8(proc.readAllStandardError()).trimmed());
  return res;
}

void ActionEngine::runCustomActionById(const QString &actionId) {
  if (!m_settings) {
    return;
  }
  const QVariantMap entry = m_settings->customActionById(actionId);
  if (entry.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("Custom action not found"), true);
    return;
  }
  const QString name = entry.value(QStringLiteral("name")).toString().trimmed();
  const QString behavior = entry.value(QStringLiteral("outputBehavior")).toString();
  executeCustomCommand(
    name.isEmpty() ? QStringLiteral("Custom Action") : name,
    entry.value(QStringLiteral("command")).toString(),
    behavior.isEmpty() ? QStringLiteral("auto") : behavior
  );
}

void ActionEngine::executeCustomCommand(const QString &actionLabel,
                                        const QString &rawTemplate,
                                        const QString &outputBehavior) {
  if (!m_model || m_model->count() == 0) {
    Q_EMIT toastMessage(QStringLiteral("Shelf is empty"), true);
    return;
  }
  if (m_busy) {
    return;
  }

  const QString cmdTemplate = rawTemplate.trimmed();
  if (cmdTemplate.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("Configure a Custom Action command in Settings first"), true);
    return;
  }

  const QStringList paths = m_model->materializeEffectiveToLocalPaths();
  if (paths.isEmpty()) {
    Q_EMIT toastMessage(QStringLiteral("No files available for custom action"), true);
    return;
  }

  QStringList quotedPaths;
  quotedPaths.reserve(paths.size());
  for (const QString &p : paths) {
    quotedPaths.push_back(shellQuote(p));
  }

  const QString expanded = expandCommandTemplate(cmdTemplate, quotedPaths);
  const QString behavior = outputBehavior.trimmed().isEmpty()
    ? QStringLiteral("auto")
    : outputBehavior.trimmed().toLower();

  auto *proc = new QProcess(this);
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("KDROPSHELF_FILE"), paths.first());
  env.insert(QStringLiteral("KDROPSHELF_FILES"), paths.join(QLatin1Char('\n')));
  proc->setProcessEnvironment(env);
  setBusy(true);

  const QString label = actionLabel.trimmed().isEmpty() ? QStringLiteral("Custom Action") : actionLabel.trimmed();
  auto *timeout = new QTimer(proc);
  timeout->setSingleShot(true);
  connect(timeout, &QTimer::timeout, this, [this, proc, label]() {
    if (proc->state() != QProcess::NotRunning) {
      proc->setProperty("kdsTimedOut", true);
      proc->kill();
      setBusy(false);
      Q_EMIT toastMessage(QStringLiteral("%1 timed out after 30s").arg(label), true);
      Q_EMIT customActionFinished(false, QStringLiteral("Timed out after 30s"));
    }
  });

  connect(proc, &QProcess::finished, this,
          [this, proc, timeout, label, behavior](int exitCode, QProcess::ExitStatus exitStatus) {
            timeout->stop();
            const bool timedOut = proc->property("kdsTimedOut").toBool();
            const QString out = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
            const QString err = QString::fromUtf8(proc->readAllStandardError()).trimmed();
            proc->deleteLater();
            if (timedOut) {
              return;
            }
            setBusy(false);

            const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0);
            if (ok) {
              if (behavior == QStringLiteral("copy")) {
                if (!out.isEmpty()) {
                  writeClipboardText(out);
                  Q_EMIT toastMessage(QStringLiteral("%1: copied to clipboard").arg(label), false);
                } else {
                  Q_EMIT toastMessage(QStringLiteral("%1 completed").arg(label), false);
                }
              } else if (behavior == QStringLiteral("none")) {
                Q_EMIT toastMessage(QStringLiteral("%1 completed").arg(label), false);
              } else if (behavior == QStringLiteral("notify")) {
                Q_EMIT toastMessage(
                  out.isEmpty() ? QStringLiteral("%1 completed").arg(label) : out.left(80),
                  false
                );
              } else {
                if (out.startsWith(QStringLiteral("http://")) || out.startsWith(QStringLiteral("https://"))) {
                  writeClipboardText(out);
                  Q_EMIT toastMessage(QStringLiteral("%1: URL copied to clipboard").arg(label), false);
                } else {
                  Q_EMIT toastMessage(
                    out.isEmpty() ? QStringLiteral("%1 completed").arg(label) : out.left(80),
                    false
                  );
                }
              }
            } else {
              Q_EMIT toastMessage(
                err.isEmpty() ? QStringLiteral("%1 failed (exit %2)").arg(label).arg(exitCode) : err.left(80),
                true
              );
            }
            Q_EMIT customActionFinished(ok, ok ? out : err);
          });

  connect(proc, &QProcess::errorOccurred, this, [this, proc, timeout, label](QProcess::ProcessError err) {
    if (err == QProcess::FailedToStart) {
      timeout->stop();
      setBusy(false);
      proc->deleteLater();
      Q_EMIT toastMessage(QStringLiteral("Failed to launch %1").arg(label), true);
      Q_EMIT customActionFinished(false, QString());
    }
  });

  proc->start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), expanded});
  timeout->start(30000);
}
