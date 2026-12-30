#include "agentbridge.h"

#include <cstdio>
#include <string>
#include <thread>
#include <iostream>

#include <QTimer>
#include <QProcess>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkProxy>
#include <QCoreApplication>

#include "mcpserver.h"

static constexpr int RETRY_MS = 500;
static constexpr int LAUNCH_TIMEOUT_MS = 30000;
// ponytail: fixed time for the app to find the Flipper after it opened, ask the app if this is ever too short
static constexpr int DEVICE_WAIT_MS = 5000;

int AgentBridge::run(int &argc, char **argv)
{
    QCoreApplication app(argc, argv);
    AgentBridge bridge;

    // Waiting for input blocks, on Windows there is no other way for a pipe
    std::thread([&bridge]() {
        std::string line;
        while(std::getline(std::cin, line)) {
            const auto data = QByteArray::fromStdString(line);
            QMetaObject::invokeMethod(&bridge, [&bridge, data]() { bridge.onLine(data); }, Qt::QueuedConnection);
        }
        // The agent is gone. Leaving also withdraws what it was waiting for.
        QMetaObject::invokeMethod(qApp, &QCoreApplication::quit, Qt::QueuedConnection);
    }).detach();

    const auto result = app.exec();
    std::fflush(stdout);
    std::_Exit(result); // The thread may still be reading
}

AgentBridge::AgentBridge()
{
    m_network.setProxy(QNetworkProxy::NoProxy);
}

void AgentBridge::onLine(const QByteArray &line)
{
    if(line.trimmed().isEmpty()) {
        return;
    }

    const auto message = QJsonDocument::fromJson(line).object();
    const auto method = message["method"].toString();
    const auto key = [](const QJsonValue &id) { return QJsonDocument(QJsonArray {id}).toJson(QJsonDocument::Compact); };

    if(method == QLatin1String("notifications/cancelled")) {
        // Closing the connection withdraws the call in the app
        if(const auto reply = m_pending.take(key(message["params"].toObject()["requestId"]))) {
            reply->abort();
        }
        return;
    } else if(!method.isEmpty() && !message.contains("id")) {
        return;
    }

    if(method == QLatin1String("initialize")) {
        m_initialize = message;
        m_isIntroduced = false;
    }

    if(method == QLatin1String("tools/call")) {
        const auto id = key(message["id"]);
        m_pending.insert(id, nullptr);
        forward(id, message);
    } else {
        // The rest works without the app, which should not pop up whenever an agent starts
        write(QJsonDocument(McpServer::describe(message)).toJson(QJsonDocument::Compact));
    }
}

void AgentBridge::forward(const QByteArray &id, const QJsonObject &message)
{
    if(!m_pending.contains(id)) {
        return; // Cancelled in the meantime
    }

    const auto isIntroduction = !m_isIntroduced && !m_initialize.isEmpty();

    // Read every time: there is no secret before the app has run once
    QNetworkRequest request {QUrl(McpServer::savedUrl())};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    auto *reply = m_network.post(request, QJsonDocument(isIntroduction ? m_initialize : message).toJson(QJsonDocument::Compact));
    m_pending[id] = reply;
    connect(reply, &QNetworkReply::requestSent, reply, [=]() { reply->setProperty("isSent", true); });

    connect(reply, &QNetworkReply::finished, this, [=]() {
        reply->deleteLater();

        if(!m_pending.contains(id)) {
            return;

        } else if(reply->error() && !reply->property("isSent").toBool()) {
            // The app is not open. Not by error code: on macOS a refused connection is an "unknown" error.
            m_isIntroduced = false;

            if(!m_launch.isValid()) {
                m_launch.start();
                const auto appImage = qEnvironmentVariable("APPIMAGE");

                QProcess app;
                app.setProgram(appImage.isEmpty() ? QCoreApplication::applicationFilePath() : appImage);
                // Our output belongs to the agent
                app.setStandardOutputFile(QProcess::nullDevice());
                app.setStandardErrorFile(QProcess::nullDevice());
                app.startDetached();
            }

            if(m_launch.elapsed() > LAUNCH_TIMEOUT_MS) {
                m_launch.invalidate();
                answer(id, message, QStringLiteral("Error: the qFlipper Agent app did not open. Ask the user to open it, then try again."));
            } else {
                retry(id, message, RETRY_MS);
            }

        } else if(reply->error() == QNetworkReply::ContentNotFoundError && reply->request().url() != QUrl(McpServer::savedUrl())) {
            // The app opened for the first time, and saved its secret, while this was still connecting
            retry(id, message, 0);

        } else if(reply->error()) {
            answer(id, message, QStringLiteral("Error: the qFlipper Agent app closed or refused the connection (%1). Try again.").arg(reply->errorString()));

        } else if(isIntroduction) {
            m_isIntroduced = true;
            const auto isNew = m_launch.isValid();
            m_launch.invalidate();
            retry(id, message, isNew ? DEVICE_WAIT_MS : 0);

        } else {
            m_pending.remove(id);
            write(reply->readAll());
        }
    });
}

void AgentBridge::retry(const QByteArray &id, const QJsonObject &message, int delay)
{
    QTimer::singleShot(delay, this, [=]() { forward(id, message); });
}

void AgentBridge::answer(const QByteArray &id, const QJsonObject &message, const QString &error)
{
    m_pending.remove(id);
    write(QJsonDocument(McpServer::textResult(message["id"], error)).toJson(QJsonDocument::Compact));
}

void AgentBridge::write(const QByteArray &data)
{
    std::fwrite(data.constData(), 1, data.size(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}
