#include "mcpserver.h"

#include <QTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QRandomGenerator>

#include "ai/aichat.h"
#include "ai/weblink.h"

Q_LOGGING_CATEGORY(LOG_MCP, "MCP")

static constexpr quint16 PORT = 47830;
static constexpr int MAX_HEADER_SIZE = 16 * 1024;
static constexpr int MAX_BODY_SIZE = 1024 * 1024;

static constexpr int MAX_WAIT_MS = 45000;

static const auto INTRODUCE_TOOL = QStringLiteral("introduce_yourself");
static const auto WAIT_TOOL = QStringLiteral("wait_for_result");
static const auto SECRET_KEY = QStringLiteral("McpSecret");
static const auto PROTOCOL_VERSIONS = {QStringLiteral("2025-06-18"), QStringLiteral("2025-03-26"), QStringLiteral("2025-11-25")};

McpServer::McpServer(AiChat *chat, QObject *parent):
    QObject(parent),
    m_chat(chat),
    m_secret(m_settings.value(SECRET_KEY).toString())
{
    if(m_secret.isEmpty()) {
        // Kept, so that agents stay connected after a restart
        quint32 random[4];
        QRandomGenerator::system()->fillRange(random);
        m_secret = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(random), sizeof(random)).toHex());
        m_settings.setValue(SECRET_KEY, m_secret);
        m_settings.sync(); // The bridge reads it from the file as soon as this listens
    }

    connect(&m_server, &QTcpServer::newConnection, this, [=]() {
        while(auto *socket = m_server.nextPendingConnection()) {
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QTcpSocket::readyRead, this, [=]() { onReadyRead(socket); });
        }
    });

    if(!m_server.listen(QHostAddress::LocalHost, PORT)) {
        qCWarning(LOG_MCP).noquote() << "Agents cannot connect:" << m_server.errorString();
    }
}

const QString McpServer::url() const
{
    return m_server.isListening() ? QStringLiteral("http://127.0.0.1:%1/%2/mcp").arg(PORT).arg(m_secret) : QString();
}

quint16 McpServer::port()
{
    return PORT;
}

void McpServer::setWebLink(const WebLink *link)
{
    m_webLink = link;
}

const QString McpServer::savedUrl()
{
    return QStringLiteral("http://127.0.0.1:%1/%2/mcp").arg(PORT).arg(QSettings().value(SECRET_KEY).toString());
}

// The body of a message that is sent in pieces ("chunked"). Null while there is more to come.
static const QByteArray joinChunks(const QByteArray &data, int position)
{
    QByteArray body("");

    while(true) {
        const auto lineEnd = data.indexOf("\r\n", position);
        if(lineEnd < 0) {
            return QByteArray();
        }

        bool isNumber;
        const auto size = data.mid(position, lineEnd - position).split(';').first().trimmed().toInt(&isNumber, 16);

        if(!isNumber || size <= 0) {
            return body; // The end, or nonsense that will not parse either
        } else if(data.size() - lineEnd - 4 < size) {
            return QByteArray();
        }

        body += data.mid(lineEnd + 2, size);
        position = lineEnd + 2 + size + 2;
    }
}

// One request per connection
void McpServer::onReadyRead(QTcpSocket *socket)
{
    const auto data = socket->peek(MAX_HEADER_SIZE + MAX_BODY_SIZE);
    const auto headerSize = data.indexOf("\r\n\r\n");

    if(headerSize < 0 || headerSize > MAX_HEADER_SIZE) {
        if(data.size() > MAX_HEADER_SIZE) {
            respond(socket, "431 Request Header Fields Too Large");
        }
        return;
    }

    const auto lines = data.left(headerSize).split('\n');
    const auto request = lines.first().trimmed().split(' ');

    QHash<QByteArray, QByteArray> headers;
    for(auto i = 1; i < lines.size(); ++i) {
        const auto colon = lines[i].indexOf(':');
        headers.insert(lines[i].left(colon).trimmed().toLower(), lines[i].mid(colon + 1).trimmed());
    }

    const auto isPath = [&](const QString &secret) { return request.value(1) == QStringLiteral("/%1/mcp").arg(secret).toLatin1(); };
    const auto isFromWeb = m_webLink && !m_webLink->secret().isEmpty() && isPath(m_webLink->secret());
    // The tunnel leads here for everybody, and the address for this computer must not work through it
    const auto isLocal = !headers.contains("cf-ray") && isPath(m_secret);

    if(request.size() != 3 || !(isFromWeb || isLocal)) {
        respond(socket, "404 Not Found");
        return;
    } else if(isLocal && headers.contains("origin")) {
        // Only browsers send this, and no web page has any business here
        respond(socket, "403 Forbidden");
        return;
    } else if(request[0] != "POST") {
        respond(socket, "405 Method Not Allowed");
        return;
    }

    const auto isChunked = headers.value("transfer-encoding").toLower() == "chunked";
    const auto chunks = isChunked ? joinChunks(data, headerSize + 4) : QByteArray();

    bool isNumber;
    const auto bodySize = headers.value("content-length").toInt(&isNumber);

    if(isChunked) {
        if(chunks.isNull()) {
            if(data.size() >= MAX_BODY_SIZE) {
                respond(socket, "413 Content Too Large");
            }
            return;
        }
    } else if(!isNumber || bodySize < 0) {
        respond(socket, "411 Length Required");
        return;
    } else if(bodySize > MAX_BODY_SIZE) {
        respond(socket, "413 Content Too Large");
        return;
    } else if(headers.value("expect").toLower() == "100-continue" && data.size() == headerSize + 4 && bodySize > 0) {
        socket->write("HTTP/1.1 100 Continue\r\n\r\n");
        return;
    } else if(data.size() < headerSize + 4 + bodySize) {
        return;
    }

    socket->disconnect(this);
    socket->readAll();

    const auto document = QJsonDocument::fromJson(isChunked ? chunks : data.mid(headerSize + 4, bodySize));

    if(document.isObject()) {
        handleMessage(socket, document.object());
    } else {
        respondError(socket, QJsonValue(), -32700, QStringLiteral("Expected one JSON-RPC message"));
    }
}

void McpServer::handleMessage(QTcpSocket *socket, const QJsonObject &message)
{
    const auto method = message.value("method").toString();
    const auto params = message.value("params").toObject();

    if(method == QLatin1String("initialize")) {
        const auto client = params.value("clientInfo").toObject();
        const auto name = client.value("title").toString(client.value("name").toString());

        // ponytail: one label for all agents, sessions would be needed to tell several at once apart
        m_chat->introduceAgent(name);
        qCInfo(LOG_MCP).noquote() << "Agent connected:" << name;
    }

    if(!message.contains("id")) {
        // A notification
        respond(socket, "202 Accepted");
    } else if(method == QLatin1String("tools/call")) {
        callTool(socket, message.value("id"), params);
    } else {
        respond(socket, "200 OK", describe(message));
    }
}

const QJsonObject McpServer::describe(const QJsonObject &message)
{
    const auto id = message.value("id");
    const auto method = message.value("method").toString();
    const auto params = message.value("params").toObject();

    const auto result = [=](const QJsonObject &result) -> QJsonObject {
        return {{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
    };

    if(method == QLatin1String("initialize")) {
        const auto wanted = params.value("protocolVersion").toString();
        const auto isKnown = std::find(PROTOCOL_VERSIONS.begin(), PROTOCOL_VERSIONS.end(), wanted) != PROTOCOL_VERSIONS.end();

        return result({
            {"protocolVersion", isKnown ? wanted : *PROTOCOL_VERSIONS.begin()},
            {"capabilities", QJsonObject {{"tools", QJsonObject()}}},
            {"serverInfo", QJsonObject {{"name", "flipper"}, {"title", "Flipper Zero"}, {"version", APP_VERSION}}},
            {"instructions", QString(AiTools::systemPrompt() + QStringLiteral("\n- Call introduce_yourself before your first Flipper action, so that the app shows the user who is in control."))}
        });

    } else if(method == QLatin1String("ping")) {
        return result({});

    } else if(method == QLatin1String("tools/list")) {
        QJsonArray tools;

        for(const auto &entry : AiTools::definitions()) {
            const auto function = entry.toObject().value("function").toObject();
            const auto name = function.value("name").toString();

            tools.append(QJsonObject {
                {"name", name},
                {"description", function.value("description")},
                {"inputSchema", function.value("parameters")},
                {"annotations", QJsonObject {{"readOnlyHint", !AiTools::needsApproval(name)}}}
            });
        }

        tools.append(QJsonObject {
            {"name", INTRODUCE_TOOL},
            {"description", "Tell the app which model you are. Call this once, before your first Flipper action. The app shows it to the user."},
            {"inputSchema", QJsonObject {
                {"type", "object"}, {"required", QJsonArray {"model"}}, {"properties", QJsonObject {
                    {"model", QJsonObject {{"type", "string"}, {"description", "Your exact model name and version, for example Claude Opus 5.6"}}}
                }}
            }},
            {"annotations", QJsonObject {{"readOnlyHint", true}}}
        });

        tools.append(QJsonObject {
            {"name", WAIT_TOOL},
            {"description", "Get the result of a call that was not finished yet. Call it again until it is."},
            {"inputSchema", QJsonObject {
                {"type", "object"}, {"properties", QJsonObject {{"job", QJsonObject {{"type", "integer"}}}}}, {"required", QJsonArray {"job"}}
            }},
            {"annotations", QJsonObject {{"readOnlyHint", true}}}
        });

        return result({{"tools", tools}});

    } else {
        return {{"jsonrpc", "2.0"}, {"id", id}, {"error", QJsonObject {{"code", -32601}, {"message", "Unknown method"}}}};
    }
}

void McpServer::callTool(QTcpSocket *socket, const QJsonValue &id, const QJsonObject &params)
{
    const auto name = params.value("name").toString();
    const auto arguments = params.value("arguments").toObject();

    if(name == INTRODUCE_TOOL) {
        const auto model = arguments.value("model").toString().trimmed();

        if(!model.isEmpty()) {
            m_chat->introduceAgent(model);
        }
        respondText(socket, id, model.isEmpty() ? QStringLiteral("Error: \"model\" is required") : QStringLiteral("The app shows you as %1").arg(model));
        return;

    } else if(name == WAIT_TOOL) {
        waitForJob(arguments.value("job").toInt(), socket, id);
        return;
    }

    // Shared, as the number is only known after the call
    const auto number = std::make_shared<int>(0);

    *number = m_chat->runForAgent(name, arguments, [=](const QString &text, const QByteArray &png) {
        auto &job = m_jobs[*number];
        job.isDone = true;
        job.text = text;
        job.png = png;

        if(job.socket) {
            const auto finished = m_jobs.take(*number);
            respondText(finished.socket, finished.id, finished.text, finished.png);
        }
    });

    // Results nobody came back for
    while(m_jobs.size() > 20 && m_jobs.first().isDone) {
        m_jobs.erase(m_jobs.begin());
    }

    m_jobs.insert(*number, {nullptr, id, false, QString(), QByteArray()});
    waitForJob(*number, socket, id);
}

void McpServer::waitForJob(int number, QTcpSocket *socket, const QJsonValue &id)
{
    if(!m_jobs.contains(number)) {
        respondText(socket, id, QStringLiteral("Error: there is no such job, or its result was already delivered"));
        return;
    }

    auto &job = m_jobs[number];

    if(job.isDone) {
        const auto finished = m_jobs.take(number);
        respondText(socket, id, finished.text, finished.png);
        return;
    }

    job.socket = socket;
    job.id = id;

    // An agent that gave up must not have its action approved later
    connect(socket, &QTcpSocket::disconnected, this, [=]() {
        if(m_jobs.contains(number) && m_jobs[number].socket == socket) {
            m_jobs[number].socket = nullptr;
            m_chat->cancelForAgent(number);
        }
    });

    QTimer::singleShot(MAX_WAIT_MS, socket, [=]() {
        if(m_jobs.contains(number) && m_jobs[number].socket == socket) {
            m_jobs[number].socket = nullptr;
            const auto state = !m_chat->approval().isEmpty() ? QStringLiteral("waiting for the user to approve it in the app") :
                               m_chat->progress().isEmpty() ? QStringLiteral("still working") : m_chat->progress();
            respondText(socket, id, QStringLiteral("Not finished yet: %1. Call %2 with job %3 to get the result. Do not start it again.").arg(state, WAIT_TOOL).arg(number));
        }
    });
}

void McpServer::respondText(QTcpSocket *socket, const QJsonValue &id, const QString &text, const QByteArray &png)
{
    respond(socket, "200 OK", textResult(id, text, png));
}

const QJsonObject McpServer::textResult(const QJsonValue &id, const QString &text, const QByteArray &png)
{
    QJsonArray content {QJsonObject {{"type", "text"}, {"text", text}}};
    if(!png.isEmpty()) {
        content.append(QJsonObject {{"type", "image"}, {"mimeType", "image/png"}, {"data", QString::fromLatin1(png.toBase64())}});
    }

    const QJsonObject result {{"content", content}, {"isError", text.startsWith(QLatin1String("Error: "))}};
    return {{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
}

void McpServer::respond(QTcpSocket *socket, const QByteArray &status, const QJsonObject &body)
{
    const auto data = body.isEmpty() ? QByteArray() : QJsonDocument(body).toJson(QJsonDocument::Compact);

    socket->write("HTTP/1.1 " + status + "\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
                  QByteArray::number(data.size()) + "\r\n\r\n" + data);
    socket->disconnectFromHost();
}

void McpServer::respondError(QTcpSocket *socket, const QJsonValue &id, int code, const QString &text)
{
    respond(socket, "200 OK", {{"jsonrpc", "2.0"}, {"id", id}, {"error", QJsonObject {{"code", code}, {"message", text}}}});
}
