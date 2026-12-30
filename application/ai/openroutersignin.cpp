#include "openroutersignin.h"

#include <QUrlQuery>
#include <QTcpSocket>
#include <QJsonObject>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QCryptographicHash>

static constexpr int TIMEOUT_MS = 10 * 60 * 1000;

static const auto PAGE = QByteArrayLiteral(
    "<!doctype html><meta charset=utf-8><title>qFlipper Agent</title><body style='background:#0d0203;color:#ff2e2e;font:20px monospace;"
    "display:grid;place-items:center;height:90vh'><p>%1</p>");

static const QByteArray randomText()
{
    quint32 random[8];
    QRandomGenerator::system()->fillRange(random);
    return QByteArray(reinterpret_cast<const char*>(random), sizeof(random)).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

OpenRouterSignIn::OpenRouterSignIn(const QUrl &server, QObject *parent):
    QObject(parent),
    m_server(server)
{
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(TIMEOUT_MS);
    connect(&m_timeout, &QTimer::timeout, this, [=]() {
        m_listener.close();
        emit finished(QByteArray());
    });

    connect(&m_listener, &QTcpServer::newConnection, this, [=]() {
        while(auto *socket = m_listener.nextPendingConnection()) {
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QTcpSocket::readyRead, this, [=]() { onRequest(socket); });
        }
    });
}

const QUrl OpenRouterSignIn::start()
{
    // Asking again just opens another page
    if(!m_listener.isListening() && !m_listener.listen(QHostAddress::LocalHost)) {
        return {};
    }

    m_path = '/' + randomText();
    m_verifier = randomText();
    m_timeout.start();

    const auto challenge = QCryptographicHash::hash(m_verifier, QCryptographicHash::Sha256).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("callback_url"), QStringLiteral("http://localhost:%1%2").arg(m_listener.serverPort()).arg(QString::fromLatin1(m_path)));
    query.addQueryItem(QStringLiteral("code_challenge"), QString::fromLatin1(challenge));
    query.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));

    auto page = m_server.resolved(QUrl(QStringLiteral("/auth")));
    page.setQuery(query);
    return page;
}

void OpenRouterSignIn::onRequest(QTcpSocket *socket)
{
    if(!socket->canReadLine()) {
        if(socket->bytesAvailable() > 8192) {
            socket->abort();
        }
        return;
    }

    const auto parts = socket->readLine().split(' ');
    const auto url = QUrl::fromEncoded(parts.value(1));
    const auto isOurs = parts.value(0) == "GET" && url.path().toLatin1() == m_path;
    const auto code = QUrlQuery(url).queryItemValue(QStringLiteral("code"), QUrl::FullyDecoded);

    auto page = PAGE;
    page.replace("%1", !isOurs ? "Not found" : code.isEmpty() ? "Cancelled. You can close this page." : "Done. You can close this page and go back to qFlipper Agent.");
    socket->disconnect(this);
    socket->write((isOurs ? "HTTP/1.1 200 OK" : "HTTP/1.1 404 Not Found") + QByteArrayLiteral("\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nContent-Length: ") +
                  QByteArray::number(page.size()) + "\r\n\r\n" + page);
    socket->disconnectFromHost();

    if(isOurs) {
        m_timeout.stop();
        m_listener.close();

        if(code.isEmpty()) {
            emit finished(QByteArray());
        } else {
            exchange(code);
        }
    }
}

void OpenRouterSignIn::exchange(const QString &code)
{
    QNetworkRequest request(m_server.resolved(QUrl(QStringLiteral("/api/v1/auth/keys"))));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout();

    const QJsonObject body {{"code", code}, {"code_verifier", QString::fromLatin1(m_verifier)}, {"code_challenge_method", "S256"}};
    auto *reply = m_network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));

    connect(reply, &QNetworkReply::finished, this, [=]() {
        reply->deleteLater();
        emit finished(QJsonDocument::fromJson(reply->readAll()).object()["key"].toString().toLatin1());
    });
}
