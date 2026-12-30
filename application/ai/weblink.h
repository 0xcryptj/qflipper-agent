#pragma once

#include <QFile>
#include <QTimer>
#include <QObject>
#include <QProcess>
#include <QNetworkAccessManager>

// For AI that runs in the cloud (Grok Bot, Muse...) and cannot reach this computer: a private web address that leads
// to the MCP server of this app, through a Cloudflare quick tunnel. Off until the user turns it on, new every time.
class WebLink : public QObject
{
    Q_OBJECT
    // Empty while off
    Q_PROPERTY(QString url READ url NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)

public:
    WebLink(quint16 port, QObject *parent = nullptr);
    ~WebLink();

    const QString &url() const;
    bool busy() const;
    const QString &status() const;

    // What the address has to contain, empty while off
    const QString &secret() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

    // The address in what the tunnel program prints, empty if it is not there
    static const QString findAddress(const QByteArray &output);

signals:
    void changed();

private:
    void download();
    void launch();
    void onOutput();
    void check();
    void end(const QString &status);
    void setStatus(const QString &status);

    quint16 m_port;
    QString m_url;
    QString m_address; // Known before it works
    QString m_secret;
    QString m_status;
    QByteArray m_output;

    QProcess m_tunnel;
    QTimer m_timeout;
    QTimer m_checkTimer;
    QNetworkAccessManager m_network;
    QNetworkReply *m_download;
};
