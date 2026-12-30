#include "keystore.h"

#include <QFile>
#include <QSettings>

#ifdef Q_OS_WINDOWS
#include <qt_windows.h>
#include <wincrypt.h>

static const QByteArray convert(const QByteArray &data, bool isProtecting)
{
    DATA_BLOB in {static_cast<DWORD>(data.size()), reinterpret_cast<BYTE*>(const_cast<char*>(data.data()))};
    DATA_BLOB out {};

    const auto isDone = isProtecting ? CryptProtectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out) :
                                       CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out);
    if(!isDone) {
        return {};
    }

    const QByteArray result(reinterpret_cast<const char*>(out.pbData), static_cast<int>(out.cbData));
    LocalFree(out.pbData);
    return result;
}
#else
// ponytail: like the command line tools of the AI providers do it, use the system's keyring if this app ever ships widely
static const QByteArray convert(const QByteArray &data, bool)
{
    return data;
}
#endif

static const QString name(const QString &host)
{
    return QStringLiteral("AiKeys/") + host;
}

const QByteArray KeyStore::read(const QString &host)
{
    const auto saved = QByteArray::fromBase64(QSettings().value(name(host)).toByteArray());
    return saved.isEmpty() ? saved : convert(saved, false);
}

void KeyStore::write(const QString &host, const QByteArray &key)
{
    QSettings settings;

    if(key.isEmpty()) {
        settings.remove(name(host));
        return;
    }

    settings.setValue(name(host), convert(key, true).toBase64());
    settings.sync();
    QFile::setPermissions(settings.fileName(), QFile::ReadOwner | QFile::WriteOwner);
}
