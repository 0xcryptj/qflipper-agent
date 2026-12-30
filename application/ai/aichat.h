#pragma once

#include <QHash>
#include <QTimer>
#include <QObject>
#include <QSettings>
#include <QJsonArray>
#include <QStringList>
#include <QVariantList>
#include <QNetworkAccessManager>

#include <functional>

#include "aitools.h"
#include "installer.h"
#include "openroutersignin.h"

class ApplicationBackend;
class DeviceMetrics;
class AbstractOperation;

namespace Flipper {
namespace Zero {
class ProtobufSession;
}}

// Chat with a model that can use the Flipper through the app's own USB session.
// Talks to any OpenAI-compatible server (Ollama, OpenRouter, OpenAI, LM Studio...).
class AiChat : public QObject
{
    Q_OBJECT
    // Entries: {role: user | assistant | tool | error, text}
    Q_PROPERTY(QVariantList messages READ messages NOTIFY messagesChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // What a long job is doing, empty if there is none
    Q_PROPERTY(QString progress READ progress NOTIFY progressChanged)
    // {summary, detail} while waiting for the user, empty otherwise
    Q_PROPERTY(QVariantMap approval READ approval NOTIFY approvalChanged)
    Q_PROPERTY(bool autoApprove READ autoApprove WRITE setAutoApprove NOTIFY autoApproveChanged)
    // Only a model on this computer may use the Flipper: no hosted ones and no outside agents
    Q_PROPERTY(bool localOnly READ localOnly WRITE setLocalOnly NOTIFY localOnlyChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl WRITE setServerUrl NOTIFY serverUrlChanged)
    Q_PROPERTY(QString model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(QStringList models READ models NOTIFY modelsChanged)
    // How connecting to a hosted AI is going
    Q_PROPERTY(QString setupStatus READ setupStatus NOTIFY setupStatusChanged)
    // Ollama runs, but has nothing to run
    Q_PROPERTY(bool needsModel READ needsModel NOTIFY modelsChanged)
    Q_PROPERTY(bool downloading READ isDownloading NOTIFY modelsChanged)
    // The outside agent that is in control now, empty if it is the chat's own model
    Q_PROPERTY(QString agent READ agent NOTIFY agentChanged)

public:
    AiChat(ApplicationBackend *backend, const DeviceMetrics *metrics, QObject *parent = nullptr);

    const QVariantList &messages() const;
    bool busy() const;
    const QString &progress() const;
    const QVariantMap approval() const;

    bool autoApprove() const;
    void setAutoApprove(bool set);

    bool localOnly() const;
    void setLocalOnly(bool set);

    const QString serverUrl() const;
    void setServerUrl(const QString &url);

    const QString model() const;
    void setModel(const QString &model);
    const QStringList &models() const;

    const QString &agent() const;
    // What the next calls of an outside agent are labelled with
    void introduceAgent(const QString &name);

    Q_INVOKABLE void send(const QString &text);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void clear();
    Q_INVOKABLE void answerApproval(bool approved);
    Q_INVOKABLE void refreshModels();

    const QString &setupStatus() const;
    bool needsModel() const;
    bool isDownloading() const;
    // Opens the browser, where the user allows it
    Q_INVOKABLE void signIn();
    // For a key of a known provider, or of the current server
    Q_INVOKABLE void useKey(const QString &key);
    Q_INVOKABLE void useThisComputer();
    Q_INVOKABLE void chooseServer(const QString &url);
    // For Ollama without any model
    Q_INVOKABLE void downloadModel();

    // Runs one tool for an outside agent, after whatever is going on now. The PNG is empty unless the tool shows the screen.
    using AgentReply = std::function<void(const QString &text, const QByteArray &png)>;
    int runForAgent(const QString &name, const QJsonObject &args, const AgentReply &reply);
    // Drops a call that has not been approved yet. What already runs is finished: half a flash is worse.
    void cancelForAgent(int id);

signals:
    void messagesChanged();
    void busyChanged();
    void progressChanged();
    void approvalChanged();
    void autoApproveChanged();
    void localOnlyChanged();
    void serverUrlChanged();
    void modelChanged();
    void modelsChanged();
    void agentChanged();
    void setupStatusChanged();

private:
    void setSetupStatus(const QString &status);
    void log(const QString &role, const QString &text);
    void setBusy(bool set);
    void setAgent(const QString &agent);
    void fail(const QString &text);

    QNetworkRequest networkRequest(const QUrl &url) const;
    void requestReply();
    void processReply(const QByteArray &body);

    void nextAgentCall();
    void nextCall();
    void runCall();
    void finishCall(const QString &result);
    void attachScreen();
    const QByteArray screenPng() const;

    Flipper::Zero::ProtobufSession *rpc() const;
    // Runs callback when the operation is done, unless the call has been abandoned in the meantime
    void whenDone(AbstractOperation *operation, const std::function<void()> &callback);

    void getDeviceInfo();
    void listFiles(const QString &path);
    void readFile(const QString &path);
    void deleteFile(const QString &path);
    void openApp(const QString &name, const QString &file);
    void pressButtons(QStringList buttons);

    ApplicationBackend *m_backend;
    Installer m_installer;
    OpenRouterSignIn m_signIn;
    QString m_setupStatus;
    bool m_needsModel;
    bool m_isDownloading;
    QNetworkAccessManager m_network;
    QSettings m_settings;

    QVariantList m_messages;
    QJsonArray m_history;
    QStringList m_models;
    QHash<QString, bool> m_hasVision;

    QList<AiTools::Call> m_calls; // First one is current
    QTimer m_callTimeout;

    struct AgentCall {
        int id;
        AiTools::Call call;
        AgentReply reply;
    };

    QList<AgentCall> m_agentCalls; // First one is current if m_isAgentCall is set
    int m_lastAgentCall;
    QString m_agentName;
    QString m_agent;
    QTimer m_agentTimeout;
    bool m_isAgentCall;
    int m_ticket;                 // Changes whenever pending callbacks become stale
    int m_rounds;

    bool m_busy;
    bool m_awaitingApproval;
    bool m_autoApprove;
    bool m_localOnly;
    bool m_screenRequested;
};
