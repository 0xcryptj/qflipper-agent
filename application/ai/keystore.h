#pragma once

#include <QString>

// API keys the user entered, by server. Encrypted for this user on Windows, readable by this user only elsewhere.
namespace KeyStore {
    const QByteArray read(const QString &host);
    void write(const QString &host, const QByteArray &key); // Empty to forget it
}
