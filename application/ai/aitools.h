#pragma once

#include <QImage>
#include <QString>
#include <QJsonArray>
#include <QUrl>
#include <QJsonObject>

#include "screenframe.h"

// Everything the AI may do, minus the I/O. Kept free of the device and the network so it can be tested alone.
namespace AiTools {

struct Call {
    QString id;
    QString name;
    QJsonObject args;
    QString error; // Not empty if the call must not be run
};

const QString systemPrompt();
const QJsonArray definitions();

// Turns one entry of the "tool_calls" array into a checked call. Unknown tools and bad arguments set Call::error.
Call parseCall(const QJsonObject &toolCall);

// True for anything that changes the Flipper's state. Unknown names need approval too.
// Turns the address of a file's page on GitHub into that of the file. Invalid unless it is a plain https address.
QUrl downloadUrl(const QString &url);
// Why the Flipper could not use this script or playlist, empty if it can
const QString contentProblem(const QString &path, const QString &content);
bool needsApproval(const QString &name);

// What the user sees, both when approving a call and in the chat log
const QString summary(const Call &call);
const QString detail(const Call &call);

// Absolute, no "..", no control characters
bool isSafePath(const QString &path);

const QImage frameImage(const ScreenFrame &frame, int scale = 1);
// Two rows of pixels per line of text, for models that cannot see images
const QString frameText(const ScreenFrame &frame);

// Name of the environment variable holding the key for this host. Keys never leave for a different host.
const QByteArray keyVariable(const QString &host);
// The provider a key belongs to, empty if it does not show
const QString keyServer(const QString &key);
// A good one that is not the most expensive
const QString defaultModel(const QStringList &models);
// The entries of a server's model list that can chat, newest first
const QStringList chatModels(const QJsonArray &entries);

}
