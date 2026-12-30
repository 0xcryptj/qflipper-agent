#pragma once

#include <QObject>
#include <QSettings>
#include <QJsonObject>
#include <QVariantList>

// Finds the AI apps on this computer and connects them to the Flipper when the user says yes.
// They start this program with "mcp", see AgentBridge.
class AgentApps : public QObject
{
    Q_OBJECT
    // Entries: {id, name, connected, asked}. "asked" is set once the user has answered yes or no.
    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    // What happened last
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    // The app that is being connected now
    Q_PROPERTY(QString current READ current NOTIFY currentChanged)
    // For apps that are not listed
    Q_PROPERTY(QString manualConfig READ manualConfig CONSTANT)

public:
    AgentApps(QObject *parent = nullptr);

    const QVariantList &apps() const;
    const QString &status() const;
    const QString &current() const;
    const QString manualConfig() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void connectApp(const QString &id);
    Q_INVOKABLE void disconnectApp(const QString &id);
    Q_INVOKABLE void dismiss(const QString &id);

    // For the installers, these wait until it is done
    const QStringList ids() const;
    bool connectNow(const QString &id);
    void disconnectAll();

signals:
    void appsChanged();
    void statusChanged();
    void currentChanged();

private:
    struct App {
        QString id;
        QString name;
        QString file;    // Its settings
        QString section; // Where servers are listed in there, empty for TOML
        QString tool;    // Its command line program, which has to do the change if there is one
        QString hint;    // What the user does next
        QJsonObject extra = {}; // What its entries have besides the command
    };

    const QList<App> installedApps() const;
    void change(const QString &id, bool isAdding);
    void changeNow(const QString &id, bool isAdding);
    bool isConnected(const QString &id) const;
    void finish(const App &app, bool isAdding, const QString &error);
    void markAsked(const QString &id);

    QSettings m_settings;
    QVariantList m_apps;
    QString m_status;
    QString m_current;
};
