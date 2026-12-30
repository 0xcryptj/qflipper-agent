#pragma once

#include <QMap>
#include <QObject>
#include <QPointer>
#include <QJsonValue>
#include <QTcpSocket>
#include <QSettings>
#include <QTcpServer>
#include <QJsonObject>

class AiChat;
class WebLink;

// Lets the user's own AI agents (Claude Code, Codex...) use the Flipper through this app: an MCP server
// ("Streamable HTTP") reachable from this computer only. The secret in its address keeps web pages and
// other users out. Agents get the same tools as the chat, with the same approvals.
class McpServer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString url READ url CONSTANT)

public:
    McpServer(AiChat *chat, QObject *parent = nullptr);
    const QString url() const;
    static quint16 port();
    // Also lets agents in that come over the web link, which is only valid while it is on
    void setWebLink(const WebLink *link);

    // Where the app can be reached, also from another process
    static const QString savedUrl();
    // The answer to everything but tool calls, which needs no Flipper
    static const QJsonObject describe(const QJsonObject &message);
    static const QJsonObject textResult(const QJsonValue &id, const QString &text, const QByteArray &png = QByteArray());

private:
    void onReadyRead(QTcpSocket *socket);
    void handleMessage(QTcpSocket *socket, const QJsonObject &message);
    void callTool(QTcpSocket *socket, const QJsonValue &id, const QJsonObject &params);
    void waitForJob(int number, QTcpSocket *socket, const QJsonValue &id);
    static void respondText(QTcpSocket *socket, const QJsonValue &id, const QString &text, const QByteArray &png = QByteArray());

    static void respond(QTcpSocket *socket, const QByteArray &status, const QJsonObject &body = {});
    static void respondError(QTcpSocket *socket, const QJsonValue &id, int code, const QString &text);

    // Some agents give up on a call after a minute, so a longer one is answered early and picked up with wait_for_result
    struct Job {
        QPointer<QTcpSocket> socket; // Whoever is waiting for the result now
        QJsonValue id;
        bool isDone;
        QString text;
        QByteArray png;
    };

    QMap<int, Job> m_jobs;

    AiChat *m_chat;
    const WebLink *m_webLink = nullptr;
    QTcpServer m_server;
    QSettings m_settings;
    QString m_secret;
};
