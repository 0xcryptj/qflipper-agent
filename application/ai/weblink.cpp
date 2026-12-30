#include "weblink.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QSaveFile>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QLoggingCategory>
#include <QRandomGenerator>
#include <QCryptographicHash>
#include <QRegularExpression>

Q_LOGGING_CATEGORY(LOG_LINK, "WEBLINK")

static constexpr int START_TIMEOUT_MS = 60000;
// Cloudflare can take this long to publish a new address, see github.com/cloudflare/cloudflared/issues/1835
static constexpr int PUBLISH_TIMEOUT_MS = 30 * 60 * 1000;
static constexpr int CHECK_INTERVAL_MS = 15000;
static constexpr int NETWORK_TIMEOUT_MS = 30000;

static const auto VERSION = QStringLiteral("2026.12.2");

#if defined(Q_OS_WINDOWS)
static const auto PACKAGE = QStringLiteral("cloudflared-windows-amd64.exe");
static const auto CHECKSUM = QByteArrayLiteral("6957105acaf646bd45a85f651057bde93738a7124dc41d6324f8abfe530a7264");
#elif defined(Q_OS_MAC) && defined(Q_PROCESSOR_ARM)
static const auto PACKAGE = QStringLiteral("cloudflared-darwin-arm64.tgz");
static const auto CHECKSUM = QByteArrayLiteral("9a01239dc2fbdb1af4b7ea7230db612069ae2e6a2ca4466ee70e18b04b7156e3");
#elif defined(Q_OS_MAC)
static const auto PACKAGE = QStringLiteral("cloudflared-darwin-amd64.tgz");
static const auto CHECKSUM = QByteArrayLiteral("f64432dc7b116f78f70853900cc2bb2fd8bc2d9b38acd704b23dcdce2cacfa97");
#elif defined(Q_PROCESSOR_ARM)
static const auto PACKAGE = QStringLiteral("cloudflared-linux-arm64");
static const auto CHECKSUM = QByteArrayLiteral("4dcab96c353485a9b7f3919c2762f2875560553469460c821a696b6f16e2d947");
#else
static const auto PACKAGE = QStringLiteral("cloudflared-linux-amd64");
static const auto CHECKSUM = QByteArrayLiteral("758796d8fdea3c095a6899865e50a7a80b99d12d63a6e0e881ac14dcb1da51c2");
#endif

static const QDir folder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/cloudflared-") + VERSION;
}

static bool isGenuine(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() == CHECKSUM;
}

WebLink::WebLink(quint16 port, QObject *parent):
    QObject(parent),
    m_port(port),
    m_download(nullptr)
{
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [=]() { end(m_address.isEmpty() ? tr("Cloudflare did not answer. Check your internet connection and try again.") :
                                                                        tr("Cloudflare did not publish the link. Try again later.")); });

    m_checkTimer.setInterval(CHECK_INTERVAL_MS);
    connect(&m_checkTimer, &QTimer::timeout, this, &WebLink::check);

    m_tunnel.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_tunnel, &QProcess::readyRead, this, &WebLink::onOutput);

    connect(&m_tunnel, &QProcess::errorOccurred, this, [=](QProcess::ProcessError error) {
        if(error == QProcess::FailedToStart) {
            end(tr("Could not start the web link: %1").arg(m_tunnel.errorString()));
        }
    });

    connect(&m_tunnel, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [=]() {
        if(!m_secret.isEmpty()) {
            qCWarning(LOG_LINK).noquote() << m_output.right(1000);
            end(tr("The web link was closed. Turn it on again to get a new one."));
        }
    });
}

WebLink::~WebLink()
{
    m_secret.clear();
    m_tunnel.disconnect(this);
    m_tunnel.kill();
    m_tunnel.waitForFinished(2000);
}

const QString &WebLink::url() const
{
    return m_url;
}

bool WebLink::busy() const
{
    return !m_secret.isEmpty() && m_url.isEmpty();
}

const QString &WebLink::status() const
{
    return m_status;
}

const QString &WebLink::secret() const
{
    return m_secret;
}

const QString WebLink::findAddress(const QByteArray &output)
{
    // Its errors mention api.trycloudflare.com
    static const QRegularExpression address(QStringLiteral("https://(?!api\\.)[a-z0-9-]+\\.trycloudflare\\.com"));
    // Before this line the address leads nowhere
    return output.contains("Registered tunnel connection") ? address.match(QString::fromLatin1(output)).captured() : QString();
}

void WebLink::start()
{
    if(!m_secret.isEmpty()) {
        return;
    }

    quint32 random[4];
    QRandomGenerator::system()->fillRange(random);
    m_secret = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(random), sizeof(random)).toHex());

    QFile package(folder().filePath(PACKAGE));

    if(package.open(QIODevice::ReadOnly) && isGenuine(package.readAll())) {
        package.close();
        launch();
    } else {
        download();
    }
}

void WebLink::stop()
{
    end(QString());
}

void WebLink::end(const QString &status)
{
    m_secret.clear();
    m_url.clear();
    m_address.clear();
    m_timeout.stop();
    m_checkTimer.stop();

    if(m_download) {
        m_download->abort();
    }

    m_tunnel.kill();
    setStatus(status);
}

void WebLink::setStatus(const QString &status)
{
    m_status = status;
    emit changed();
}

void WebLink::download()
{
    setStatus(tr("Downloading the connection program..."));

    QNetworkRequest request(QUrl(QStringLiteral("https://github.com/cloudflare/cloudflared/releases/download/%1/%2").arg(VERSION, PACKAGE)));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(NETWORK_TIMEOUT_MS);

    auto *reply = m_network.get(request);
    m_download = reply;

    connect(reply, &QNetworkReply::downloadProgress, this, [=](qint64 received, qint64 total) {
        if(total > 0 && m_download == reply) {
            setStatus(tr("Downloading the connection program: %1%").arg(received * 100 / total));
        }
    });

    connect(reply, &QNetworkReply::finished, this, [=]() {
        reply->deleteLater();
        m_download = nullptr;

        if(m_secret.isEmpty()) {
            return; // Turned off in the meantime
        }

        const auto data = reply->readAll();
        QSaveFile file(folder().filePath(PACKAGE));

        if(reply->error() || !isGenuine(data)) {
            end(tr("The download failed. Check your internet connection and try again."));
        } else if(!folder().mkpath(QStringLiteral(".")) || !file.open(QIODevice::WriteOnly) || file.write(data) != data.size() ||
                  !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner) || !file.commit()) {
            end(tr("Could not save the connection program: %1").arg(file.errorString()));
        } else {
            launch();
        }
    });
}

void WebLink::launch()
{
    setStatus(tr("Opening the web link..."));

    // The one of an earlier link may still be closing
    m_tunnel.waitForFinished(2000);
    m_output.clear();

    auto program = folder().filePath(PACKAGE);
#if defined(Q_OS_MAC)
    QProcess::execute(QStringLiteral("tar"), {QStringLiteral("-xzf"), program, QStringLiteral("-C"), folder().path()});
    program = folder().filePath(QStringLiteral("cloudflared"));
#endif

    // An empty configuration, as one of the user's own tunnels would replace ours
    QFile config(folder().filePath(QStringLiteral("empty.yml")));
    config.open(QIODevice::WriteOnly);
    config.close();

    m_timeout.start(START_TIMEOUT_MS);
    m_tunnel.start(program, {
        QStringLiteral("tunnel"), QStringLiteral("--no-autoupdate"), QStringLiteral("--config"), config.fileName(),
        QStringLiteral("--url"), QStringLiteral("http://127.0.0.1:%1").arg(m_port)
    });
}

void WebLink::onOutput()
{
    m_output += m_tunnel.readAll();

    if(!busy() || !m_address.isEmpty()) {
        m_output = m_output.right(4096);
        return;
    }

    m_address = findAddress(m_output);

    if(!m_address.isEmpty()) {
        setStatus(tr("Cloudflare is publishing your link. This takes a few minutes, sometimes 20. Leave the app open."));
        m_timeout.start(PUBLISH_TIMEOUT_MS);
        m_checkTimer.start();
    }
}

void WebLink::check()
{
    const auto address = m_address;
    const auto get = [=](const QUrl &url) {
        QNetworkRequest request(url);
        request.setTransferTimeout(CHECK_INTERVAL_MS - 1000);
        // Another try has to look the name up again
        request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);

        auto *reply = m_network.get(request);
        connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
        return reply;
    };

    // Not asked on this computer before the name exists, as it would remember that it does not
    auto *lookup = get(QUrl(QStringLiteral("https://dns.google/resolve?type=A&name=") + QUrl(address).host()));

    connect(lookup, &QNetworkReply::finished, this, [=]() {
        if(address != m_address || !busy() || QJsonDocument::fromJson(lookup->readAll()).object()["Answer"].toArray().isEmpty()) {
            return;
        }

        const auto url = QStringLiteral("%1/%2/mcp").arg(address, m_secret);
        auto *visit = get(QUrl(url));

        connect(visit, &QNetworkReply::finished, this, [=]() {
            // What our own server says to a visit without a question
            if(address == m_address && busy() && visit->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 405) {
                m_timeout.stop();
                m_checkTimer.stop();
                m_url = url;
                setStatus(QString());
            }
        });
    });
}
