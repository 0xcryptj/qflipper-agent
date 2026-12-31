#include "aichat.h"

#include <QUrl>
#include <QBuffer>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QDesktopServices>
#include <QRegularExpression>
#include <QLoggingCategory>

#include "keystore.h"
#include "applicationbackend.h"

#include "flipperzero/flipperzero.h"
#include "flipperzero/devicestate.h"
#include "flipperzero/screenstreamer.h"
#include "flipperzero/protobufsession.h"

#include "flipperzero/rpc/appstartoperation.h"
#include "flipperzero/rpc/guisendinputoperation.h"
#include "flipperzero/rpc/storagelistoperation.h"
#include "flipperzero/rpc/storageremoveoperation.h"
#include "flipperzero/rpc/storagereadoperation.h"
#include "flipperzero/rpc/storagestatoperation.h"
#include "flipperzero/rpc/storagewriteoperation.h"

Q_LOGGING_CATEGORY(LOG_AI, "AI")

using namespace Flipper;
using namespace Zero;

static constexpr int MAX_ROUNDS = 25;
static constexpr int MAX_AGENT_NAME = 60;
static constexpr int AGENT_TIMEOUT_MS = 5 * 60 * 1000;
static constexpr int MAX_LISTED_FILES = 200;
static constexpr quint64 MAX_READ_SIZE = 16 * 1024;

static constexpr int CALL_TIMEOUT_MS = 30000;
static constexpr int MODEL_TIMEOUT_MS = 5 * 60 * 1000; // Local models can be slow to load
static constexpr int BUTTON_INTERVAL_MS = 150;
static constexpr int SCREEN_SETTLE_MS = 500;

static const auto SERVER_URL_KEY = QStringLiteral("AiServerUrl");
static const auto LOCAL_SERVER = QStringLiteral("http://127.0.0.1:11434/v1");
static const auto OPENROUTER_SERVER = QStringLiteral("https://openrouter.ai/api/v1");
static const auto LM_STUDIO_SERVER = QStringLiteral("http://127.0.0.1:1234/v1");
// Small enough for most computers, can use tools and see the screen
static const auto STARTER_MODEL = QStringLiteral("qwen3-vl:4b");
static const auto LOCAL_ONLY_KEY = QStringLiteral("AiLocalOnly");
static const auto MODEL_KEY = QStringLiteral("AiModel");
static const auto SCREEN_NOTE = QStringLiteral("Current Flipper screen:");

static bool isLocal(const QUrl &url)
{
    return url.host() == QLatin1String("127.0.0.1") || url.host() == QLatin1String("localhost") || url.host() == QLatin1String("::1");
}

AiChat::AiChat(ApplicationBackend *backend, const DeviceMetrics *metrics, QObject *parent):
    QObject(parent),
    m_backend(backend),
    m_installer(metrics, [this]() { return rpc(); }),
    m_signIn(OPENROUTER_SERVER),
    m_needsModel(false),
    m_isDownloading(false),
    m_lastAgentCall(0),
    m_isAgentCall(false),
    m_ticket(0),
    m_rounds(0),
    m_busy(false),
    m_awaitingApproval(false),
    m_autoApprove(false),
    m_localOnly(m_settings.value(LOCAL_ONLY_KEY, false).toBool()),
    m_screenRequested(false)
{
    m_callTimeout.setSingleShot(true);
    m_callTimeout.setInterval(CALL_TIMEOUT_MS);
    connect(&m_callTimeout, &QTimer::timeout, this, [=]() {
        finishCall(QStringLiteral("Error: the Flipper did not answer in time"));
    });

    m_agentTimeout.setSingleShot(true);
    m_agentTimeout.setInterval(AGENT_TIMEOUT_MS);
    connect(&m_agentTimeout, &QTimer::timeout, this, [=]() { setAgent(QString()); });

    connect(&m_installer, &Installer::progressChanged, this, &AiChat::progressChanged);

    connect(&m_signIn, &OpenRouterSignIn::finished, this, [=](const QByteArray &key) {
        if(key.isEmpty()) {
            setSetupStatus(tr("Not signed in. Try again, or paste a key."));
        } else {
            useKey(QString::fromLatin1(key));
        }
    });

    refreshModels();
}

const QString AiChat::progress() const
{
    const auto &progress = m_installer.progress();
    return progress.isEmpty() && !m_calls.isEmpty() && !m_isAgentCall ? tr("Working") : progress;
}

const QVariantList &AiChat::messages() const
{
    return m_messages;
}

bool AiChat::busy() const
{
    return m_busy;
}

const QVariantMap AiChat::approval() const
{
    if(!m_awaitingApproval) {
        return {};
    }

    return {
        {QStringLiteral("summary"), m_isAgentCall ? QStringLiteral("%1: %2").arg(m_agent, AiTools::summary(m_calls.first())) : AiTools::summary(m_calls.first())},
        {QStringLiteral("detail"), AiTools::detail(m_calls.first())}
    };
}

bool AiChat::autoApprove() const
{
    return m_autoApprove;
}

void AiChat::setAutoApprove(bool set)
{
    // Deliberately not saved: every launch starts with approvals on
    if(set != m_autoApprove) {
        m_autoApprove = set;
        emit autoApproveChanged();
    }
}

bool AiChat::localOnly() const
{
    return m_localOnly;
}

void AiChat::setLocalOnly(bool set)
{
    if(set == m_localOnly) {
        return;
    }

    m_localOnly = set;
    m_settings.setValue(LOCAL_ONLY_KEY, set);
    emit localOnlyChanged();

    if(set) {
        // What an agent already runs is finished, half a flash is worse
        if(!m_isAgentCall || m_awaitingApproval) {
            stop();
        }
        setAgent(QString());
        nextAgentCall();
    }

    if(set && !isLocal(QUrl(serverUrl()))) {
        useThisComputer();
    } else {
        // Ollama may also offer models that run elsewhere
        m_models.clear();
        emit modelsChanged();
        refreshModels();
    }
}

const QString AiChat::serverUrl() const
{
    return m_settings.value(SERVER_URL_KEY, LOCAL_SERVER).toString();
}

void AiChat::setServerUrl(const QString &url)
{
    auto newUrl = url.trimmed();

    while(newUrl.endsWith('/')) {
        newUrl.chop(1);
    }

    if(newUrl == serverUrl()) {
        return;
    } else if(m_localOnly && !isLocal(QUrl(newUrl))) {
        setSetupStatus(tr("\"Local AI only\" is on, and this one is not on this computer."));
        return;
    }

    stop();
    m_settings.setValue(SERVER_URL_KEY, newUrl);
    emit serverUrlChanged();

    m_models.clear();
    m_hasVision.clear();
    emit modelsChanged();

    setModel(QString());
    refreshModels();
}

const QString AiChat::model() const
{
    return m_settings.value(MODEL_KEY).toString();
}

void AiChat::setModel(const QString &newModel)
{
    if(newModel != model()) {
        m_settings.setValue(MODEL_KEY, newModel);
        emit modelChanged();
    }
}

const QStringList &AiChat::models() const
{
    return m_models;
}

const QString &AiChat::setupStatus() const
{
    return m_setupStatus;
}

void AiChat::setSetupStatus(const QString &status)
{
    if(status != m_setupStatus) {
        m_setupStatus = status;
        emit setupStatusChanged();
    }
}

void AiChat::signIn()
{
    const auto page = m_signIn.start();
    setSetupStatus(!page.isEmpty() && QDesktopServices::openUrl(page) ? tr("Say yes in your browser, then come back.") :
                                                                       tr("Could not open your browser. Paste a key instead."));
}

void AiChat::useKey(const QString &text)
{
    const auto key = text.trimmed();
    // Several providers have keys like OpenAI's, so those only count for it if nothing else was chosen
    const auto known = AiTools::keyServer(key);
    const auto server = !known.isEmpty() ? known :
                        key.startsWith(QLatin1String("sk-")) && isLocal(serverUrl()) ? QStringLiteral("https://api.openai.com/v1") : serverUrl();

    if(key.isEmpty()) {
        return;
    } else if(server == serverUrl() && isLocal(server)) {
        setSetupStatus(tr("Choose above which AI this key is for, then try again."));
        return;
    }

    KeyStore::write(QUrl(server).host(), key.toLatin1());
    setSetupStatus(tr("Connecting..."));

    if(server == serverUrl()) {
        refreshModels();
    } else {
        setServerUrl(server);
    }
}

void AiChat::useThisComputer()
{
    setSetupStatus(tr("Looking for AI models on this computer..."));

    if(serverUrl() == LOCAL_SERVER) {
        refreshModels();
    } else {
        setServerUrl(LOCAL_SERVER);
    }
}

void AiChat::chooseServer(const QString &url)
{
    setSetupStatus(QString());
    setServerUrl(url);
}

bool AiChat::needsModel() const
{
    return m_needsModel && !m_isDownloading;
}

bool AiChat::isDownloading() const
{
    return m_isDownloading;
}

void AiChat::downloadModel()
{
    if(!needsModel()) {
        return;
    }

    m_isDownloading = true;
    emit modelsChanged();
    setSetupStatus(tr("Downloading %1...").arg(STARTER_MODEL));

    auto *reply = m_network.post(networkRequest(QUrl(LOCAL_SERVER).resolved(QUrl(QStringLiteral("/api/pull")))),
                                 QJsonDocument(QJsonObject {{"model", STARTER_MODEL}}).toJson());
    const auto error = std::make_shared<QString>();

    // One object per line. The progress starts over for every part, nearly everything is in the first one.
    connect(reply, &QNetworkReply::readyRead, this, [=]() {
        while(reply->canReadLine()) {
            const auto line = QJsonDocument::fromJson(reply->readLine()).object();
            const auto total = line["total"].toDouble();

            if(line.contains("error")) {
                *error = line["error"].toString();
            } else if(total > 100e6 && isLocal(serverUrl())) {
                setSetupStatus(tr("Downloading %1: %2% of %3 GB").arg(STARTER_MODEL).arg(int(line["completed"].toDouble() * 100 / total)).arg(total / 1e9, 0, 'f', 1));
            }
        }
    });

    connect(reply, &QNetworkReply::finished, this, [=]() {
        reply->deleteLater();
        m_isDownloading = false;

        if(!isLocal(serverUrl())) {
            return;
        } else if(reply->error() || !error->isEmpty()) {
            setSetupStatus(tr("The download failed: %1").arg(error->isEmpty() ? reply->errorString() : *error));
            emit modelsChanged();
        } else {
            refreshModels();
        }
    });
}

void AiChat::send(const QString &text)
{
    if(m_busy || text.trimmed().isEmpty()) {
        return;
    }

    setAgent(QString());
    log(QStringLiteral("user"), text.trimmed());
    m_history.append(QJsonObject {{"role", "user"}, {"content", text.trimmed()}});

    m_rounds = 0;
    setBusy(true);
    requestReply();
}

void AiChat::stop()
{
    if(!m_busy) {
        return;
    }

    ++m_ticket;
    m_callTimeout.stop();
    m_installer.cancel();

    // Servers reject a history where a tool call has no result
    for(const auto &call : qAsConst(m_calls)) {
        if(m_isAgentCall) {
            break;
        }
        m_history.append(QJsonObject {{"role", "tool"}, {"tool_call_id", call.id}, {"content", "Stopped by the user"}});
    }

    m_calls.clear();
    emit progressChanged();
    m_screenRequested = false;
    m_awaitingApproval = false;
    emit approvalChanged();

    log(QStringLiteral("tool"), tr("Stopped"));

    if(m_isAgentCall) {
        m_isAgentCall = false;
        m_agentCalls.takeFirst().reply(QStringLiteral("Error: stopped by the user"), QByteArray());
    }

    setBusy(false);
}

void AiChat::clear()
{
    stop();
    m_history = QJsonArray();
    m_messages.clear();
    emit messagesChanged();
}

void AiChat::answerApproval(bool approved)
{
    if(!m_awaitingApproval) {
        return;
    }

    m_awaitingApproval = false;
    emit approvalChanged();

    if(approved) {
        runCall();
    } else {
        log(QStringLiteral("tool"), tr("Declined: %1").arg(AiTools::summary(m_calls.first())));
        finishCall(QStringLiteral("The user declined this action"));
    }
}

void AiChat::refreshModels()
{
    const auto server = serverUrl();
    const QUrl url(server);
    m_needsModel = false;

    const auto useModels = [=](const QStringList &models) {
        if(server != serverUrl()) {
            return;
        }

        m_models = models;
        emit modelsChanged();

        if(!m_setupStatus.isEmpty()) {
            setSetupStatus(!models.isEmpty() ? (isLocal(url) ? tr("Ready. The AI on this computer is connected.") : tr("Connected to %1.").arg(url.host())) :
                           isLocal(url) ? m_needsModel ? tr("Ollama is ready. It still needs a model.") : tr("No AI is running on this computer yet.") :
                                          tr("%1 did not accept this. Check the key and try again.").arg(url.host()));
        }

        if(m_localOnly && !models.contains(model())) {
            setModel(QString());
        }

        if(model().isEmpty() && !models.isEmpty()) {
            // Being able to see the screen matters more than anything else
            const auto seeing = std::find_if(models.begin(), models.end(), [=](const QString &name) { return m_hasVision.value(name, false); });
            setModel(seeing != models.end() ? *seeing : AiTools::defaultModel(models));
        }
    };

    const auto listGeneric = [=]() {
        // The filter is only known to OpenRouter, others ignore it
        auto *reply = m_network.get(networkRequest(QUrl(server + QStringLiteral("/models?supported_parameters=tools"))));
        connect(reply, &QNetworkReply::finished, this, [=]() {
            reply->deleteLater();
            useModels(AiTools::chatModels(QJsonDocument::fromJson(reply->readAll()).object()["data"].toArray()));
        });
    };

    const auto findLmStudio = [=]() {
        auto *reply = m_network.get(networkRequest(QUrl(LM_STUDIO_SERVER + QStringLiteral("/models"))));
        connect(reply, &QNetworkReply::finished, this, [=]() {
            reply->deleteLater();
            const auto isThere = !QJsonDocument::fromJson(reply->readAll()).object()["data"].toArray().isEmpty();

            if(isThere && server == serverUrl()) {
                setServerUrl(LM_STUDIO_SERVER);
            } else {
                useModels({});
            }
        });
    };

    if(server == OPENROUTER_SERVER) {
        // It shows its models to everybody, so that says nothing about being signed in
        auto *reply = m_network.get(networkRequest(QUrl(server + QStringLiteral("/key"))));
        connect(reply, &QNetworkReply::finished, this, [=]() {
            reply->deleteLater();
            if(reply->error()) {
                useModels({});
            } else {
                listGeneric();
            }
        });
        return;
    } else if(!isLocal(url)) {
        listGeneric();
        return;
    }

    // Ollama also tells which models can use tools and see images
    auto *reply = m_network.get(networkRequest(url.resolved(QUrl(QStringLiteral("/api/tags")))));
    connect(reply, &QNetworkReply::finished, this, [=]() {
        reply->deleteLater();
        const auto entries = QJsonDocument::fromJson(reply->readAll()).object()["models"].toArray();

        if(server != serverUrl()) {
            return;
        } else if(reply->error() && server == LOCAL_SERVER) {
            findLmStudio();
            return;
        } else if(server == LOCAL_SERVER && entries.isEmpty()) {
            m_needsModel = true;
            useModels({});
            return;
        } else if(reply->error() || entries.isEmpty()) {
            listGeneric();
            return;
        }

        QStringList models;
        for(const auto &entry : entries) {
            const auto name = entry.toObject()["name"].toString();
            const auto capabilities = entry.toObject()["capabilities"].toArray();

            if(m_localOnly && !entry.toObject()["remote_host"].toString().isEmpty()) {
                continue;
            } else if(capabilities.isEmpty() || capabilities.contains(QStringLiteral("tools"))) {
                models.append(name);
                m_hasVision[name] = capabilities.contains(QStringLiteral("vision"));
            }
        }
        useModels(models);
    });
}

void AiChat::log(const QString &role, const QString &text)
{
    const QVariantMap message {{QStringLiteral("role"), role}, {QStringLiteral("text"), text}};

    // The same action or error again
    if(role != QLatin1String("user") && role != QLatin1String("assistant") && !m_messages.isEmpty() && m_messages.last().toMap() == message) {
        return;
    }

    m_messages.append(message);
    emit messagesChanged();
}

void AiChat::setBusy(bool set)
{
    if(set != m_busy) {
        m_busy = set;
        emit busyChanged();

        if(!m_busy) {
            QTimer::singleShot(0, this, &AiChat::nextAgentCall);
        }
    }
}

void AiChat::fail(const QString &text)
{
    qCWarning(LOG_AI).noquote() << text;
    log(QStringLiteral("error"), text);
    setBusy(false);
}

QNetworkRequest AiChat::networkRequest(const QUrl &url) const
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    // A redirect must not carry the key to another host
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(MODEL_TIMEOUT_MS);

    const auto saved = KeyStore::read(url.host());
    const auto key = saved.isEmpty() ? qgetenv(AiTools::keyVariable(url.host()).constData()) : saved;

    if(!key.isEmpty() && (url.scheme() == QLatin1String("https") || isLocal(url))) {
        if(url.host() == QLatin1String("api.anthropic.com") && url.path().endsWith(QLatin1String("/models"))) {
            // Only its chat takes the usual header
            request.setRawHeader(QByteArrayLiteral("x-api-key"), key);
            request.setRawHeader(QByteArrayLiteral("anthropic-version"), QByteArrayLiteral("2023-06-01"));
        } else {
            request.setRawHeader(QByteArrayLiteral("Authorization"), QByteArrayLiteral("Bearer ") + key);
        }
    }

    return request;
}

// ponytail: waits for the complete answer. Stream it if long answers start to feel slow.
void AiChat::requestReply()
{
    if(model().isEmpty()) {
        fail(tr("No model selected. Is the AI server running at %1?").arg(serverUrl()));
        return;
    }

    if(m_localOnly && !(isLocal(serverUrl()) && m_models.contains(model()))) {
        fail(tr("\"Local AI only\" is on, and %1 is not a model on this computer.").arg(model()));
        return;
    }

    if(++m_rounds > MAX_ROUNDS) {
        fail(tr("Stopped after %1 steps. Send another message to continue.").arg(MAX_ROUNDS));
        return;
    }

    QJsonArray messages = m_history;
    messages.prepend(QJsonObject {{"role", "system"}, {"content", AiTools::systemPrompt()}});

    QJsonObject body {{"model", model()}, {"messages", messages}, {"tools", AiTools::definitions()}, {"stream", false}};

    if(m_hasVision.contains(model())) {
        // Only known for Ollama. Local models get about 40% faster per step without thinking.
        body["reasoning_effort"] = "none";
    }

    auto *reply = m_network.post(networkRequest(QUrl(serverUrl() + QStringLiteral("/chat/completions"))), QJsonDocument(body).toJson(QJsonDocument::Compact));

    const auto ticket = ++m_ticket;

    connect(this, &AiChat::busyChanged, reply, [=]() {
        if(!m_busy) {
            reply->abort();
        }
    });

    connect(reply, &QNetworkReply::finished, this, [=]() {
        reply->deleteLater();

        if(ticket != m_ticket) {
            return;
        }

        const auto body = reply->readAll();

        if(reply->error()) {
            // Not auto: that would be a reference into the temporary object
            const QJsonValue error = QJsonDocument::fromJson(body).object()["error"];
            const auto text = error.isObject() ? error.toObject()["message"].toString() : error.toString();
            fail(tr("AI server error: %1").arg(text.isEmpty() ? reply->errorString() : text));
        } else {
            processReply(body);
        }
    });
}

void AiChat::processReply(const QByteArray &body)
{
    const auto choices = QJsonDocument::fromJson(body).object()["choices"].toArray();
    const auto message = choices.isEmpty() ? QJsonObject() : choices.first().toObject()["message"].toObject();

    if(message.isEmpty()) {
        fail(tr("The AI server sent an answer this app does not understand"));
        return;
    }

    const auto text = message["content"].toString().trimmed();
    const auto toolCalls = message["tool_calls"].toArray();

    QJsonObject entry {{"role", "assistant"}, {"content", text}};
    if(!toolCalls.isEmpty()) {
        entry["tool_calls"] = toolCalls;
    }
    m_history.append(entry);

    if(!text.isEmpty()) {
        log(QStringLiteral("assistant"), text);
    }

    if(toolCalls.isEmpty()) {
        if(text.isEmpty()) {
            log(QStringLiteral("error"), tr("The model answered with nothing. Try rephrasing."));
        }
        setBusy(false);
        return;
    }

    for(const auto &toolCall : toolCalls) {
        m_calls.append(AiTools::parseCall(toolCall.toObject()));
    }

    nextCall();
}

const QString &AiChat::agent() const
{
    return m_agent;
}

void AiChat::introduceAgent(const QString &name)
{
    m_agentName = name.simplified().left(MAX_AGENT_NAME);

    if(!m_agent.isEmpty() && !m_agentName.isEmpty()) {
        setAgent(m_agentName);
    }
}

void AiChat::setAgent(const QString &agent)
{
    if(agent != m_agent) {
        m_agent = agent;
        emit agentChanged();
    }
}

int AiChat::runForAgent(const QString &name, const QJsonObject &args, const AgentReply &reply)
{
    m_agentCalls.append({++m_lastAgentCall, AiTools::parseCall({{"function", QJsonObject {{"name", name}, {"arguments", args}}}}), reply});
    QTimer::singleShot(0, this, &AiChat::nextAgentCall);
    return m_lastAgentCall;
}

void AiChat::cancelForAgent(int id)
{
    for(auto i = 0; i < m_agentCalls.size(); ++i) {
        if(m_agentCalls[i].id != id) {
            continue;
        } else if(i == 0 && m_isAgentCall) {
            if(m_awaitingApproval) {
                stop();
            }
        } else {
            m_agentCalls.removeAt(i);
        }
        return;
    }
}

void AiChat::nextAgentCall()
{
    while(m_localOnly && m_agentCalls.size() > (m_isAgentCall ? 1 : 0)) {
        m_agentCalls.takeLast().reply(QStringLiteral("Error: the user only lets the AI on this computer use the Flipper. They can turn off \"Local AI only\" in the app."), QByteArray());
    }

    if(m_busy || m_agentCalls.isEmpty()) {
        return;
    }

    setAgent(m_agentName.isEmpty() ? tr("Connected agent") : m_agentName);
    m_agentTimeout.start();

    m_isAgentCall = true;
    m_calls = {m_agentCalls.first().call};
    setBusy(true);
    nextCall();
}

void AiChat::nextCall()
{
    if(m_calls.isEmpty()) {
        if(m_screenRequested) {
            m_screenRequested = false;
            attachScreen();
        }
        requestReply();
        return;
    }

    const auto &call = m_calls.first();

    if(!call.error.isEmpty()) {
        qCWarning(LOG_AI).noquote() << "Rejected tool call" << call.name << call.error;
        finishCall(QStringLiteral("Error: %1").arg(call.error));
    } else if(AiTools::needsApproval(call.name) && !m_autoApprove) {
        m_awaitingApproval = true;
        emit approvalChanged();
    } else {
        runCall();
    }
}

void AiChat::runCall()
{
    const auto call = m_calls.first();
    emit progressChanged();

    // Agents look after every step, which says nothing to the user
    if(call.name != QLatin1String("look_at_screen")) {
        log(QStringLiteral("tool"), AiTools::summary(call));
    }

    static const QStringList withoutFlipper = {
        QStringLiteral("flash_esp32"), QStringLiteral("list_esp32_boards"), QStringLiteral("search_github"),
        QStringLiteral("list_github_files"), QStringLiteral("read_github_file"), QStringLiteral("read_web_page")
    };

    if(!withoutFlipper.contains(call.name) && !rpc()) {
        finishCall(QStringLiteral("Error: no Flipper is connected, or it is busy updating"));
        return;
    } else if(Installer::handles(call.name)) {
        // Has its own timeouts
        ++m_ticket;
        m_installer.run(call.name, call.args, [=](const QString &result) { finishCall(result); });
        return;
    }

    ++m_ticket;
    m_callTimeout.start();

    const auto path = call.args["path"].toString();

    if(call.name == QLatin1String("get_device_info")) {
        getDeviceInfo();
    } else if(call.name == QLatin1String("list_files")) {
        listFiles(path);
    } else if(call.name == QLatin1String("read_file")) {
        readFile(path);
    } else if(call.name == QLatin1String("delete_file")) {
        deleteFile(path);
    } else if(call.name == QLatin1String("open_app")) {
        openApp(call.args["name"].toString().trimmed(), call.args["file"].toString());
    } else if(call.name == QLatin1String("press_buttons")) {
        QStringList buttons;
        for(const auto &button : call.args["buttons"].toArray()) {
            buttons.append(button.toString());
        }
        pressButtons(buttons);
    } else if(call.name == QLatin1String("look_at_screen")) {
        if(!m_backend->screenStreamer()->isEnabled()) {
            finishCall(QStringLiteral("Error: the screen is not being streamed"));
        } else if(m_isAgentCall) {
            finishCall(QStringLiteral("The Flipper's screen:"));
        } else if(m_hasVision.value(model(), true)) {
            m_screenRequested = true;
            finishCall(QStringLiteral("The screen is attached to the next message"));
        } else {
            finishCall(QStringLiteral("You cannot see images, so this is the 128x64 screen drawn with block characters. "
                                      "If you cannot read it with certainty, say so:\n") + AiTools::frameText(m_backend->screenStreamer()->screenFrame()));
        }
    }
}

void AiChat::finishCall(const QString &result)
{
    ++m_ticket;
    m_callTimeout.stop();

    const auto call = m_calls.takeFirst();
    emit progressChanged();

    if(result.startsWith(QLatin1String("Error: "))) {
        log(QStringLiteral("error"), result.mid(7));
    }

    if(m_isAgentCall) {
        const auto showsScreen = call.name == QLatin1String("look_at_screen") && !result.startsWith(QLatin1String("Error: "));
        m_isAgentCall = false;
        m_agentCalls.takeFirst().reply(result, showsScreen ? screenPng() : QByteArray());
        setBusy(false);
        return;
    }

    m_history.append(QJsonObject {{"role", "tool"}, {"tool_call_id", call.id}, {"content", result}});

    // Not called directly, so that a row of failing calls cannot nest
    const auto ticket = m_ticket;
    QTimer::singleShot(0, this, [=]() {
        if(ticket == m_ticket && m_busy) {
            nextCall();
        }
    });
}

void AiChat::attachScreen()
{
    // Old screens are misleading and expensive, keep only the latest one
    for(auto i = 0; i < m_history.size(); ++i) {
        if(m_history[i].toObject()["content"].isArray()) {
            m_history[i] = QJsonObject {{"role", "user"}, {"content", "[An older screen was here]"}};
        }
    }

    m_history.append(QJsonObject {{"role", "user"}, {"content", QJsonArray {
        QJsonObject {{"type", "text"}, {"text", SCREEN_NOTE}},
        QJsonObject {{"type", "image_url"}, {"image_url", QJsonObject {
            {"url", QString(QStringLiteral("data:image/png;base64,") + QString::fromLatin1(screenPng().toBase64()))}
        }}}
    }}});
}

const QByteArray AiChat::screenPng() const
{
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    AiTools::frameImage(m_backend->screenStreamer()->screenFrame(), 4).save(&buffer, "PNG");
    return png;
}

ProtobufSession *AiChat::rpc() const
{
    const auto state = m_backend->backendState();
    const auto isIdle = state == ApplicationBackend::BackendState::Ready || state == ApplicationBackend::BackendState::ScreenStreaming;
    auto *device = m_backend->device();

    if(!isIdle || !device || device->deviceState()->isRecoveryMode() || !device->rpc()->isSessionUp()) {
        return nullptr;
    }

    return device->rpc();
}

void AiChat::whenDone(AbstractOperation *operation, const std::function<void()> &callback)
{
    const auto ticket = m_ticket;

    connect(operation, &AbstractOperation::finished, this, [=]() {
        const auto *request = qobject_cast<AbstractProtobufOperation*>(operation);

        if(ticket != m_ticket) {
            return;
        } else if(operation->isError()) {
            finishCall(QStringLiteral("Error: %1").arg(operation->errorString()));
        } else if(request && !request->refusal().isEmpty()) {
            finishCall(QStringLiteral("Error: the Flipper refused: %1").arg(request->refusal()));
        } else {
            callback();
        }
    });
}

void AiChat::getDeviceInfo()
{
    const auto &info = m_backend->deviceState()->deviceInfo();
    // In words, as small models mix up free and used otherwise
    const auto space = QStringLiteral("%1% free, %2% used").arg(info.storage.externalFree).arg(100 - info.storage.externalFree);

    const QJsonObject result {
        {"name", info.name},
        {"model", info.model},
        {"hardware_version", info.hardware.version},
        {"firmware_version", info.firmware.version},
        {"firmware_channel", info.firmware.channel},
        {"firmware_date", info.firmware.date.toString(Qt::ISODate)},
        {"sd_card", info.storage.isExternalPresent ? space : QStringLiteral("none inserted")}
    };

    finishCall(QJsonDocument(result).toJson(QJsonDocument::Compact));
}

void AiChat::listFiles(const QString &path)
{
    auto *operation = rpc()->storageList(path.toUtf8());

    whenDone(operation, [=]() {
        QStringList lines;

        for(const auto &file : operation->files()) {
            if(lines.size() == MAX_LISTED_FILES) {
                lines.append(QStringLiteral("... and %1 more").arg(operation->files().size() - MAX_LISTED_FILES));
                break;
            }

            lines.append(file.type == FileType::Directory ? QStringLiteral("%1/").arg(QString(file.name)) :
                                                            QStringLiteral("%1 (%2 bytes)").arg(QString(file.name)).arg(file.size));
        }

        finishCall(lines.isEmpty() ? QStringLiteral("The directory is empty") : lines.join('\n'));
    });
}

void AiChat::readFile(const QString &path)
{
    auto *stat = rpc()->storageStat(path.toUtf8());

    whenDone(stat, [=]() {
        if(!stat->hasFile() || stat->type() != StorageStatOperation::RegularFile) {
            finishCall(QStringLiteral("Error: %1 is not a file").arg(path));
            return;
        } else if(stat->size() > MAX_READ_SIZE) {
            finishCall(QStringLiteral("Error: the file has %1 bytes, more than the 16 KB limit").arg(stat->size()));
            return;
        } else if(!rpc()) {
            finishCall(QStringLiteral("Error: the Flipper was disconnected"));
            return;
        }

        auto *buffer = new QBuffer(this);
        auto *operation = rpc()->storageRead(path.toUtf8(), buffer);
        connect(operation, &QObject::destroyed, buffer, &QObject::deleteLater);

        whenDone(operation, [=]() {
            const auto data = buffer->data();
            finishCall(data.contains('\0') ? QStringLiteral("Error: this is a binary file") : QString::fromUtf8(data));
        });
    });
}

// Looks first, as the Flipper's answer to a delete request does not tell whether there was anything to delete
void AiChat::deleteFile(const QString &path)
{
    const auto slash = path.lastIndexOf('/');
    auto *list = rpc()->storageList(path.left(slash).toUtf8());

    whenDone(list, [=]() {
        const auto file = std::find_if(list->files().begin(), list->files().end(), [&](const FileInfo &other) {
            return QString::fromUtf8(other.name).compare(path.mid(slash + 1), Qt::CaseInsensitive) == 0;
        });

        if(file == list->files().end()) {
            finishCall(QStringLiteral("Error: %1 does not exist").arg(path));
            return;
        } else if(!rpc()) {
            finishCall(QStringLiteral("Error: the Flipper was disconnected"));
            return;
        }

        const auto remove = [=]() {
            whenDone(rpc()->storageRemove(path.toUtf8()), [=]() { finishCall(QStringLiteral("Deleted %1").arg(path)); });
        };

        if(file->type != FileType::Directory) {
            remove();
            return;
        }

        auto *content = rpc()->storageList(path.toUtf8());

        whenDone(content, [=]() {
            if(!content->files().isEmpty()) {
                finishCall(QStringLiteral("Error: the folder %1 still has %2 files or folders in it. Nothing was deleted.").arg(path).arg(content->files().size()));
            } else if(!rpc()) {
                finishCall(QStringLiteral("Error: the Flipper was disconnected"));
            } else {
                remove();
            }
        });
    });
}

void AiChat::openApp(const QString &name, const QString &file)
{
    auto *operation = rpc()->appStart(name.toUtf8(), file.toUtf8());

    whenDone(operation, [=]() {
        const auto ticket = m_ticket;
        QTimer::singleShot(SCREEN_SETTLE_MS, this, [=]() {
            if(ticket == m_ticket) {
                finishCall(QStringLiteral("The Flipper accepted the request to open %1").arg(name));
            }
        });
    });
}

void AiChat::pressButtons(QStringList buttons)
{
    static const QHash<QString, InputEvent::Key> keys = {
        {QStringLiteral("up"), InputEvent::Up}, {QStringLiteral("down"), InputEvent::Down},
        {QStringLiteral("left"), InputEvent::Left}, {QStringLiteral("right"), InputEvent::Right},
        {QStringLiteral("ok"), InputEvent::Ok}, {QStringLiteral("back"), InputEvent::Back}
    };

    if(!rpc()) {
        finishCall(QStringLiteral("Error: the Flipper was disconnected"));
        return;
    }

    auto name = buttons.takeFirst();
    const auto isLong = name.endsWith(QLatin1String("_long"));
    const auto key = keys.value(isLong ? name.chopped(5) : name);

    rpc()->guiSendInput(key, InputEvent::Press);
    rpc()->guiSendInput(key, isLong ? InputEvent::Long : InputEvent::Short);
    auto *release = rpc()->guiSendInput(key, InputEvent::Release);

    whenDone(release, [=]() {
        const auto ticket = m_ticket;
        QTimer::singleShot(buttons.isEmpty() ? SCREEN_SETTLE_MS : BUTTON_INTERVAL_MS, this, [=]() {
            if(ticket != m_ticket) {
                return;
            } else if(buttons.isEmpty()) {
                finishCall(QStringLiteral("Buttons sent. Look at the screen to see the effect."));
            } else {
                pressButtons(buttons);
            }
        });
    });
}
