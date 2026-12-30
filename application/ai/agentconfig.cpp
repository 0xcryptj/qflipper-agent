#include "agentconfig.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

static const QByteArray quoted(const QJsonValue &value)
{
    // An array, as a document cannot hold a single value
    const auto array = QJsonDocument(QJsonArray {value}).toJson(QJsonDocument::Compact);
    return array.mid(1, array.size() - 2);
}

static bool parse(const QByteArray &text, QJsonObject &root)
{
    const auto document = QJsonDocument::fromJson(text.trimmed().isEmpty() ? QByteArrayLiteral("{}") : text);
    root = document.object();
    return document.isObject();
}

const QByteArray AgentConfig::withoutJsonEntry(const QByteArray &text, const QString &section, const QString &name)
{
    QJsonObject root;
    if(!parse(text, root)) {
        return {};
    }

    auto entries = root.value(section).toObject();
    if(!entries.contains(name)) {
        return text;
    }

    const auto line = "\n    " + quoted(name) + ": " + quoted(entries[name]);
    entries.remove(name);
    root[section] = entries;

    for(const auto &ending : {QByteArrayLiteral(","), QByteArrayLiteral("\n  ")}) {
        QJsonObject result;
        auto edited = text;
        edited.replace(line + ending, QByteArray());

        if(parse(edited, result) && result == root) {
            return edited;
        }
    }

    // Somebody formatted the file differently
    return QJsonDocument(root).toJson();
}

const QByteArray AgentConfig::withJsonEntry(const QByteArray &text, const QString &section, const QString &name, const QJsonObject &entry)
{
    auto edited = withoutJsonEntry(text, section, name);

    QJsonObject root;
    if((edited.isEmpty() && !text.isEmpty()) || !parse(edited, root)) {
        return {};
    } else if(edited.trimmed().isEmpty()) {
        edited = QByteArrayLiteral("{}\n");
    }

    auto expected = root;
    auto entries = root.value(section).toObject();
    const auto line = "\n    " + quoted(name) + ": " + quoted(entry);

    entries[name] = entry;
    expected[section] = entries;

    const auto insertedAt = [&](int position, const QByteArray &addition) {
        auto result = edited;
        QJsonObject resultRoot;
        result.insert(position, addition);
        return parse(result, resultRoot) && resultRoot == expected ? result : QByteArray();
    };

    if(root.contains(section)) {
        const auto addition = line + (entries.size() == 1 ? "\n  " : ",");
        const auto characters = QString::fromUtf8(edited);
        const QRegularExpression opening(QString::fromUtf8(quoted(section)) + QStringLiteral("\\s*:\\s*\\{"));

        // Another object further down can have the same name
        for(auto matches = opening.globalMatch(characters); matches.hasNext();) {
            const auto result = insertedAt(characters.left(matches.next().capturedEnd()).toUtf8().size(), addition);
            if(!result.isEmpty()) {
                return result;
            }
        }
    } else {
        const auto result = insertedAt(edited.indexOf('{') + 1, "\n  " + quoted(section) + ": {" + line + "\n  }" + (root.isEmpty() ? "\n" : ","));
        if(!result.isEmpty()) {
            return result;
        }
    }

    return QJsonDocument(expected).toJson();
}

const QByteArray AgentConfig::withoutTomlEntry(const QByteArray &text, const QString &name)
{
    const auto table = QStringLiteral("mcp_servers.%1").arg(name).toUtf8();
    QByteArray result;
    auto isOurs = false;

    for(const auto &line : text.split('\n')) {
        const auto start = line.trimmed();

        if(start.startsWith('[')) {
            isOurs = start.startsWith("[" + table + "]") || start.startsWith("[" + table + ".");
        }
        if(!isOurs) {
            result += line + '\n';
        }
    }

    if(!isOurs) {
        result.chop(1);
    }
    return result;
}

const QByteArray AgentConfig::withTomlEntry(const QByteArray &text, const QString &name, const QString &command, const QStringList &args)
{
    auto result = withoutTomlEntry(text, name);

    if(!result.isEmpty() && !result.endsWith('\n')) {
        result += '\n';
    }

    // JSON strings and arrays of them are also valid TOML
    return result + "[mcp_servers." + name.toUtf8() + "]\ncommand = " + quoted(command) + "\nargs = " + quoted(QJsonArray::fromStringList(args)) + "\n";
}
