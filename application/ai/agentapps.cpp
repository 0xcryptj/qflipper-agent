#include "agentapps.h"

#include <memory>
#include <functional>

#include <QDir>
#include <QFile>
#include <QTimer>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QJsonArray>
#include <QEventLoop>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QLoggingCategory>
#include <QCoreApplication>

#include "agentconfig.h"

Q_LOGGING_CATEGORY(LOG_AGENTS, "AGENTS")

static const auto SERVER_NAME = QStringLiteral("flipper");
static const auto ASKED_KEY = QStringLiteral("AgentAppsAsked");
static constexpr int TOOL_TIMEOUT_MS = 60000;

static const QString program()
{
    // An AppImage is mounted somewhere else every time
    const auto appImage = qEnvironmentVariable("APPIMAGE");
    return QDir::toNativeSeparators(appImage.isEmpty() ? QCoreApplication::applicationFilePath() : appImage);
}

static const QJsonObject serverEntry()
{
    return {{"command", program()}, {"args", QJsonArray {"mcp"}}};
}

static const QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

static const QString findTool(const QString &name)
{
    const auto inPath = QStandardPaths::findExecutable(name);
    const auto home = QDir::homePath();

    // Apps started from the desktop often get a shorter PATH than a terminal
    return !inPath.isEmpty() ? inPath : QStandardPaths::findExecutable(name, {
        home + QStringLiteral("/.local/bin"), home + QStringLiteral("/.claude/local"), home + QStringLiteral("/.npm-global/bin"),
        QStringLiteral("/opt/homebrew/bin"), QStringLiteral("/usr/local/bin"), qEnvironmentVariable("APPDATA") + QStringLiteral("/npm")
    });
}

AgentApps::AgentApps(QObject *parent):
    QObject(parent)
{
    refresh();
}

const QVariantList &AgentApps::apps() const
{
    return m_apps;
}

const QString &AgentApps::status() const
{
    return m_status;
}

const QString &AgentApps::current() const
{
    return m_current;
}

const QString AgentApps::manualConfig() const
{
    const QJsonObject config {{"mcpServers", QJsonObject {{SERVER_NAME, serverEntry()}}}};
    return QString::fromUtf8(QJsonDocument(config).toJson());
}

const QList<AgentApps::App> AgentApps::installedApps() const
{
#if defined(Q_OS_WINDOWS)
    const auto home = qEnvironmentVariable("USERPROFILE", QDir::homePath());
    const auto config = qEnvironmentVariable("APPDATA");

    // The Microsoft Store edition sees its own copy of the folder
    const auto packages = QDir(qEnvironmentVariable("LOCALAPPDATA") + QStringLiteral("/Packages"));
    const auto claudePackages = packages.entryList({QStringLiteral("Claude_*")}, QDir::Dirs);
    const auto claudeDesktop = claudePackages.isEmpty() ? config + QStringLiteral("/Claude") :
                               packages.filePath(claudePackages.first() + QStringLiteral("/LocalCache/Roaming/Claude"));
#else
    const auto home = QDir::homePath();
#if defined(Q_OS_MAC)
    const auto config = home + QStringLiteral("/Library/Application Support");
#else
    const auto config = qEnvironmentVariable("XDG_CONFIG_HOME", home + QStringLiteral("/.config"));
#endif
    const auto claudeDesktop = config + QStringLiteral("/Claude");
#endif

    const auto claudeCode = qEnvironmentVariable("CLAUDE_CONFIG_DIR", home);
    const auto codex = qEnvironmentVariable("CODEX_HOME", home + QStringLiteral("/.codex"));
    const auto grok = qEnvironmentVariable("GROK_HOME", home + QStringLiteral("/.grok"));
    const auto claudeTool = findTool(QStringLiteral("claude"));

    const auto servers = QStringLiteral("mcpServers");
    const auto newChat = tr("Start a new chat in it and ask about your Flipper.");
    const auto restart = tr("Restart it, then ask it about your Flipper.");

    QList<App> apps;

    if(!claudeTool.isEmpty()) {
        apps.append({QStringLiteral("claude-code"), QStringLiteral("Claude Code"), claudeCode + QStringLiteral("/.claude.json"), servers, claudeTool, newChat});
    }

    const QList<App> others {
        {QStringLiteral("claude-desktop"), QStringLiteral("Claude Desktop"), claudeDesktop + QStringLiteral("/claude_desktop_config.json"), servers, QString(), restart},
        // The ChatGPT desktop app, the Codex command line and its editor extensions share these settings
        {QStringLiteral("codex"), QStringLiteral("ChatGPT / Codex"), codex + QStringLiteral("/config.toml"), QString(), QString(), restart},
        {QStringLiteral("cursor"), QStringLiteral("Cursor / Grok Build"), home + QStringLiteral("/.cursor/mcp.json"), servers, QString(), newChat},
        {QStringLiteral("grok"), QStringLiteral("Grok Terminal"), grok + QStringLiteral("/config.toml"), QString(), QString(), newChat},
        {QStringLiteral("antigravity"), QStringLiteral("Antigravity"), home + QStringLiteral("/.gemini/config/mcp_config.json"), servers, QString(), restart},
        {QStringLiteral("windsurf"), QStringLiteral("Windsurf"), home + QStringLiteral("/.codeium/windsurf/mcp_config.json"), servers, QString(), restart},
        {QStringLiteral("devin"), QStringLiteral("Devin"), home + QStringLiteral("/.config/devin/mcp_config.json"), servers, QString(), restart},
        {QStringLiteral("lmstudio"), QStringLiteral("LM Studio"), home + QStringLiteral("/.lmstudio/mcp.json"), servers, QString(), newChat},
        {QStringLiteral("muse"), QStringLiteral("Muse Code"), home + QStringLiteral("/.config/muse/settings.json"), QStringLiteral("mcp_servers"), QString(), newChat,
            // It would not start at all while this app cannot be started otherwise
            {{"transport", "stdio"}, {"mode", "optional"}}},
        {QStringLiteral("vscode"), QStringLiteral("VS Code"), config + QStringLiteral("/Code/User/mcp.json"), QStringLiteral("servers"), QString(), newChat}
    };

    for(const auto &app : others) {
        if(QFileInfo(app.file).dir().exists()) {
            apps.append(app);
        }
    }

    // Antigravity uses the same folder, so that one says nothing
    const auto geminiSettings = home + QStringLiteral("/.gemini/settings.json");
    if(QFileInfo::exists(geminiSettings)) {
        apps.append({QStringLiteral("gemini"), QStringLiteral("Gemini CLI"), geminiSettings, servers, QString(), newChat});
    }

    return apps;
}

void AgentApps::refresh()
{
    const auto asked = m_settings.value(ASKED_KEY).toStringList();
    QVariantList apps;

    for(const auto &app : installedApps()) {
        const auto text = readFile(app.file);
        // An entry of a copy of this app in another place does not count
        const auto isConnected = app.section.isEmpty() ?
            AgentConfig::withoutTomlEntry(text, SERVER_NAME) != text && text.contains(AgentConfig::withTomlEntry({}, SERVER_NAME, program(), {}).split('\n')[1]) :
            QJsonDocument::fromJson(text).object()[app.section].toObject()[SERVER_NAME].toObject()["command"].toString() == program();

        apps.append(QVariantMap {
            {QStringLiteral("id"), app.id}, {QStringLiteral("name"), app.name},
            {QStringLiteral("connected"), isConnected}, {QStringLiteral("asked"), isConnected || asked.contains(app.id)}
        });
    }

    if(apps != m_apps) {
        m_apps = apps;
        emit appsChanged();
    }
}

void AgentApps::connectApp(const QString &id)
{
    markAsked(id);
    change(id, true);
}

void AgentApps::disconnectApp(const QString &id)
{
    change(id, false);
}

void AgentApps::dismiss(const QString &id)
{
    markAsked(id);
    refresh();
}

void AgentApps::markAsked(const QString &id)
{
    auto asked = m_settings.value(ASKED_KEY).toStringList();

    if(!asked.contains(id)) {
        asked.append(id);
        m_settings.setValue(ASKED_KEY, asked);
    }
}

const QStringList AgentApps::ids() const
{
    QStringList ids;
    for(const auto &entry : m_apps) {
        ids.append(entry.toMap()[QStringLiteral("id")].toString());
    }
    return ids;
}

bool AgentApps::isConnected(const QString &id) const
{
    return std::any_of(m_apps.begin(), m_apps.end(), [&](const QVariant &entry) {
        return entry.toMap()[QStringLiteral("id")] == id && entry.toMap()[QStringLiteral("connected")].toBool();
    });
}

bool AgentApps::connectNow(const QString &id)
{
    if(!ids().contains(id)) {
        m_status = tr("%1 was not found on this computer. Found: %2").arg(id, ids().join(QStringLiteral(", ")));
        return false;
    }

    markAsked(id);
    changeNow(id, true);
    return isConnected(id);
}

void AgentApps::disconnectAll()
{
    const auto all = ids();
    for(const auto &id : all) {
        if(isConnected(id)) {
            changeNow(id, false);
        }
    }
}

void AgentApps::changeNow(const QString &id, bool isAdding)
{
    QEventLoop loop;
    connect(this, &AgentApps::statusChanged, &loop, &QEventLoop::quit, Qt::QueuedConnection);
    change(id, isAdding);
    loop.exec();
}

void AgentApps::change(const QString &id, bool isAdding)
{
    const auto apps = installedApps();
    const auto found = std::find_if(apps.begin(), apps.end(), [&](const App &app) { return app.id == id; });

    if(found == apps.end() || !m_current.isEmpty()) {
        return;
    }

    const auto app = *found;
    m_current = id;
    emit currentChanged();

    if(app.tool.isEmpty()) {
        auto text = readFile(app.file);

        if(text.trimmed().isEmpty() && app.id == QLatin1String("muse")) {
            // It refuses to run without this
            text = QByteArrayLiteral("{\n  \"schema_version\": 1\n}\n");
        }

        auto entry = serverEntry();
        for(auto it = app.extra.begin(); it != app.extra.end(); ++it) {
            entry[it.key()] = it.value();
        }

        const auto edited = app.section.isEmpty() ?
            (isAdding ? AgentConfig::withTomlEntry(text, SERVER_NAME, program(), {QStringLiteral("mcp")}) : AgentConfig::withoutTomlEntry(text, SERVER_NAME)) :
            (isAdding ? AgentConfig::withJsonEntry(text, app.section, SERVER_NAME, entry) : AgentConfig::withoutJsonEntry(text, app.section, SERVER_NAME));

        if(edited.isEmpty() && !text.isEmpty()) {
            finish(app, isAdding, tr("its settings file has an error: %1").arg(QDir::toNativeSeparators(app.file)));
            return;
        }

        QSaveFile file(app.file);
        const auto isSaved = file.open(QIODevice::WriteOnly) && file.write(edited) == edited.size() && file.commit();
        finish(app, isAdding, isSaved ? QString() : file.errorString());
        return;
    }

    // Claude Code rewrites its settings all the time, so it has to do this itself.
    // Whatever was there before goes first, as it refuses to replace it.
    const auto run = [=](const QStringList &args, const std::function<void(const QString&)> &done) {
        auto *process = new QProcess(this);
        const auto isDone = std::make_shared<bool>(false);

        const auto end = [=](const QString &error) {
            if(!*isDone) {
                *isDone = true;
                process->deleteLater();
                done(error);
            }
        };

        connect(process, &QProcess::errorOccurred, this, [=]() { end(process->errorString()); });
        connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [=](int code) {
            end(code ? QString::fromUtf8(process->readAllStandardOutput()).trimmed().section('\n', -1) : QString());
        });

        QTimer::singleShot(TOOL_TIMEOUT_MS, process, &QProcess::kill);
        process->setProcessChannelMode(QProcess::MergedChannels);
        process->setWorkingDirectory(QDir::homePath());
        process->start(app.tool, args);
        process->closeWriteChannel();
    };

    run({"mcp", "remove", "--scope", "user", SERVER_NAME}, [=](const QString &error) {
        if(isAdding) {
            run({"mcp", "add", "--scope", "user", SERVER_NAME, "--", program(), "mcp"}, [=](const QString &error) { finish(app, true, error); });
        } else {
            finish(app, false, error);
        }
    });
}

void AgentApps::finish(const App &app, bool isAdding, const QString &error)
{
    if(!error.isEmpty()) {
        qCWarning(LOG_AGENTS).noquote() << app.name << error;
        m_status = tr("Could not change %1: %2").arg(app.name, error);
    } else {
        m_status = isAdding ? tr("%1 is connected. %2").arg(app.name, app.hint) : tr("%1 is disconnected.").arg(app.name);
    }

    m_current.clear();
    refresh();
    emit currentChanged();
    emit statusChanged();
}
