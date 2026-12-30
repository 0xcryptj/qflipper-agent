#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QStringList>

// Adds this app to the settings files of other AI apps and takes it out again. Pure text in, text out.
// Everything else in those files stays as it is, a file that cannot be understood gives an empty result.
namespace AgentConfig {
    const QByteArray withJsonEntry(const QByteArray &text, const QString &section, const QString &name, const QJsonObject &entry);
    const QByteArray withoutJsonEntry(const QByteArray &text, const QString &section, const QString &name);

    const QByteArray withTomlEntry(const QByteArray &text, const QString &name, const QString &command, const QStringList &args);
    const QByteArray withoutTomlEntry(const QByteArray &text, const QString &name);
}
