#pragma once

#include <QMap>
#include <QObject>
#include <QPointer>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QNetworkReply>
#include <QNetworkAccessManager>

// "qFlipperAgent mcp": what AI apps start to reach the Flipper. Speaks MCP over stdin and stdout and passes
// the calls on to the running app, which it opens on the first one. Nothing secret ends up in their settings.
class AgentBridge : public QObject
{
    Q_OBJECT

public:
    static int run(int &argc, char **argv);

private:
    AgentBridge();

    void onLine(const QByteArray &line);
    void forward(const QByteArray &id, const QJsonObject &message);
    void retry(const QByteArray &id, const QJsonObject &message, int delay);
    void answer(const QByteArray &id, const QJsonObject &message, const QString &error);
    static void write(const QByteArray &data);

    QNetworkAccessManager m_network;
    QMap<QByteArray, QPointer<QNetworkReply>> m_pending; // Calls that still need an answer, by id
    QJsonObject m_initialize;                            // Says which agent this is
    QElapsedTimer m_launch;                              // Running while the app is being opened
    bool m_isIntroduced = false;
};
