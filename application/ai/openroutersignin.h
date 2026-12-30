#pragma once

#include <QUrl>
#include <QTimer>
#include <QTcpServer>
#include <QNetworkAccessManager>

// The user says yes in the browser and the app gets a key, see https://openrouter.ai/docs/guides/overview/auth/oauth
class OpenRouterSignIn : public QObject
{
    Q_OBJECT

public:
    OpenRouterSignIn(const QUrl &server, QObject *parent = nullptr);

    // The page to open in the browser, empty if it cannot work
    const QUrl start();

signals:
    void finished(const QByteArray &key); // Empty if there is none

private:
    void onRequest(class QTcpSocket *socket);
    void exchange(const QString &code);

    QUrl m_server;
    QTcpServer m_listener;
    QTimer m_timeout;
    QNetworkAccessManager m_network;
    QByteArray m_path; // Not guessable, so that no web page can finish the sign-in with its own code
    QByteArray m_verifier;
};
