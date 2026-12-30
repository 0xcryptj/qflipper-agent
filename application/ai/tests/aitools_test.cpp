#include <QtTest>
#include <QUrlQuery>
#include <QTcpSocket>
#include <QJsonDocument>
#include <QCryptographicHash>

#include "aitools.h"
#include "agentconfig.h"
#include "openroutersignin.h"
#include "weblink.h"
#include "../../systemreport.h"

static AiTools::Call call(const QString &name, const QJsonObject &args)
{
    const auto json = QString::fromUtf8(QJsonDocument(args).toJson());
    return AiTools::parseCall({{"id", "1"}, {"function", QJsonObject {{"name", name}, {"arguments", json}}}});
}

class AiToolsTest : public QObject
{
    Q_OBJECT

private slots:
    void onlyReadingSkipsApproval()
    {
        QStringList free;
        for(const auto &tool : AiTools::definitions()) {
            const auto name = tool.toObject()["function"].toObject()["name"].toString();
            if(!AiTools::needsApproval(name)) free.append(name);
        }
        QCOMPARE(free, QStringList({"get_device_info", "list_files", "read_file", "look_at_screen", "search_github", "list_github_files",
                                    "read_github_file", "search_apps", "list_esp32_boards"}));
        QVERIFY(AiTools::needsApproval("factory_reset"));
    }

    void definedToolsAreKnown()
    {
        for(const auto &tool : AiTools::definitions()) {
            const auto name = tool.toObject()["function"].toObject()["name"].toString();
            QVERIFY2(!call(name, {}).error.startsWith("Unknown tool"), qPrintable(name));
        }
        QVERIFY(call("factory_reset", {}).error.startsWith("Unknown tool"));
    }

    void badArgumentsAreRejected()
    {
        QVERIFY(!AiTools::parseCall({{"function", QJsonObject {{"name", "list_files"}, {"arguments", "{oops"}}}}).error.isEmpty());
        QVERIFY(!call("list_files", {}).error.isEmpty());
        QVERIFY(!call("read_file", {{"path", "ext/a"}}).error.isEmpty());
        QVERIFY(!call("read_file", {{"path", "/ext/../int/a"}}).error.isEmpty());
        QVERIFY(!call("read_file", {{"path", "/ext/a\nb"}}).error.isEmpty());
        QVERIFY(!call("create_file", {{"path", "/int/a"}, {"content", ""}}).error.isEmpty());
        QVERIFY(!call("create_file", {{"path", "/ext/a"}}).error.isEmpty());
        QVERIFY(!call("press_buttons", {{"buttons", QJsonArray()}}).error.isEmpty());
        QVERIFY(!call("press_buttons", {{"buttons", QJsonArray {"ok", "reboot"}}}).error.isEmpty());
        QVERIFY(!call("open_app", {{"name", "NFC"}, {"file", "card.nfc"}}).error.isEmpty());
    }

    void goodArgumentsAreAccepted()
    {
        QCOMPARE(call("list_files", {{"path", "/ext"}}).error, QString());
        QCOMPARE(call("create_file", {{"path", "/ext/badusb/a.txt"}, {"content", "REM hi"}}).error, QString());
        QCOMPARE(call("press_buttons", {{"buttons", QJsonArray {"ok_long", "back"}}}).error, QString());
        QCOMPARE(call("open_app", {{"name", "NFC"}}).error, QString());
        // Some servers send an object instead of a string
        QCOMPARE(AiTools::parseCall({{"function", QJsonObject {{"name", "list_files"}, {"arguments", QJsonObject {{"path", "/ext"}}}}}}).error, QString());
    }

    void frameBitsLandOnTheRightPixels()
    {
        ScreenFrame frame {QByteArray(128 * 64 / 8, '\0'), QSize(128, 64), Qt::LandscapeOrientation};
        frame.pixelData[128 + 3] = 1 << 2; // x = 3, y = 8 + 2
        const auto image = AiTools::frameImage(frame);
        QCOMPARE(qGray(image.pixel(3, 10)), 0);
        QCOMPARE(qGray(image.pixel(4, 10)), 255);
        QCOMPARE(AiTools::frameText(frame).split('\n').at(5), QString("   ") + QChar(0x2580));

        frame.orientation = Qt::InvertedLandscapeOrientation;
        QCOMPARE(qGray(AiTools::frameImage(frame).pixel(124, 53)), 0);
        frame.pixelData.chop(1);
        QVERIFY(AiTools::frameImage(frame).isNull());
    }

    void onlineCallsAreChecked()
    {
        QCOMPARE(AiTools::downloadUrl("https://github.com/a/b/blob/main/x%20y.ir?raw=1"), QUrl("https://raw.githubusercontent.com/a/b/main/x%20y.ir"));
        QVERIFY(!AiTools::downloadUrl("http://example.com/x").isValid());
        QVERIFY(!AiTools::downloadUrl("file:///C:/x").isValid());
        QVERIFY(!AiTools::downloadUrl("https://github.com@example.com/x").isValid());

        const auto download = [](const char *url, const char *path) {
            return call("download_files", {{"files", QJsonArray {QJsonObject {{"url", url}, {"path", path}}}}}).error;
        };
        QCOMPARE(download("https://example.com/tv.ir", "/ext/infrared/tv.ir"), QString());
        QVERIFY(!download("https://example.com/tv.ir", "/int/tv.ir").isEmpty());
        QVERIFY(!download("https://example.com/tv.ir", "/ext/../int/tv.ir").isEmpty());

        QVERIFY(!call("read_github_file", {{"url", "https://example.com/?q=secret"}}).error.isEmpty());
        QVERIFY(!call("list_github_files", {{"repo", "a/b/../../user"}}).error.isEmpty());
        QVERIFY(!call("delete_file", {{"path", "/ext"}}).error.isEmpty());
        QVERIFY(!call("move_file", {{"path", "/ext/a"}, {"new_path", "/int/a"}}).error.isEmpty());
    }

    void scriptsAndPlaylistsAreChecked()
    {
        QCOMPARE(AiTools::contentProblem("/ext/badusb/a.txt", "REM hi\r\nDELAY 1000\nGUI r\n\nCTRL-ALT DELETE\nSTRINGLN x"), QString());
        QVERIFY(AiTools::contentProblem("/ext/badusb/a.txt", "DELAY 5\nTYPE hello").startsWith("Line 2"));
        QCOMPARE(AiTools::contentProblem("/ext/subghz/playlist/a.txt", "# x\nsub: /ext/subghz/a.sub\n"), QString());
        QVERIFY(!AiTools::contentProblem("/ext/subghz/playlist/a.txt", "/ext/subghz/a.sub").isEmpty());
        QCOMPARE(AiTools::contentProblem("/ext/notes.txt", "anything"), QString());
    }

    void installerCallsAreChecked()
    {
        QCOMPARE(call("install_app", {{"app", "esp_flasher"}}).error, QString());
        QCOMPARE(call("flash_esp32", {{"board", "flipper-zero-wifi-dev-board"}}).error, QString());
        QVERIFY(!call("install_app", {{"app", "../../int/x"}}).error.isEmpty());
        QVERIFY(!call("install_app", {{"app", "a\n"}}).error.isEmpty());
        QVERIFY(!call("flash_esp32", {}).error.isEmpty());
        QVERIFY(!call("search_apps", {{"query", " "}}).error.isEmpty());

        for(const auto name : {"install_app", "flash_esp32", "prepare_esp32_sd_card"}) {
            QVERIFY(AiTools::needsApproval(name));
        }
        QVERIFY(!AiTools::needsApproval("search_apps"));
        QVERIFY(AiTools::detail(call("flash_esp32", {{"board", "x"}})).startsWith("ERASES EVERYTHING"));
    }

    void systemReportIsParsed()
    {
        const auto values = parseSystemReport("top 0\r\nThreads: 22, ISR Time: 1.00%, Uptime: 69h6m52s\x1b[0K\r\nHeap: total 189648, free 49328, minimum 31848, max block 34944\x1b[0K\r\n", 1000000000);
        QCOMPARE(values.value("system.threads").toInt(), 22);
        QCOMPARE(values.value("system.boottime").toLongLong(), 1000000000LL - (69 * 3600 + 6 * 60 + 52) * 1000LL);
        QCOMPARE(values.value("heap.total").toInt(), 189648);
        QCOMPARE(values.value("heap.free").toInt(), 49328);
        QVERIFY(parseSystemReport("`top` command not found").isEmpty());
    }

    void keysAreBoundToTheirHost()
    {
        QCOMPARE(AiTools::keyVariable("openrouter.ai"), QByteArray("OPENROUTER_API_KEY"));
        QCOMPARE(AiTools::keyVariable("openrouter.ai.evil.com"), QByteArray("QFLIPPER_AI_KEY"));
    }

    void settingsOfOtherAppsSurvive_data()
    {
        QTest::addColumn<QByteArray>("text");
        QTest::newRow("missing") << QByteArray();
        QTest::newRow("empty object") << QByteArray("{}");
        QTest::newRow("empty section") << QByteArray("{\"mcpServers\": {}}");
        QTest::newRow("no section") << QByteArray("{\n  \"z\": 1,\n  \"a\": \"\xc3\xa9\"\n}\n");
        QTest::newRow("others") << QByteArray("{\r\n  \"\xc3\xa9\": 1,\r\n  \"mcpServers\": {\r\n    \"z\": {\"command\": \"x\"},\r\n    \"a\": {}\r\n  },\r\n  \"b\": []\r\n}");
        QTest::newRow("decoy") << QByteArray("{\"projects\": {\"mcpServers\": {\"x\": {}}}, \"mcpServers\": {\"y\": {}}}");
    }

    void settingsOfOtherAppsSurvive()
    {
        QFETCH(QByteArray, text);
        const QJsonObject entry {{"command", "C:\\Program Files\\x.exe"}, {"args", QJsonArray {"mcp"}}};
        const auto parse = [](const QByteArray &data) { return QJsonDocument::fromJson(data).object(); };

        const auto added = AgentConfig::withJsonEntry(text, "mcpServers", "flipper", entry);
        QCOMPARE(parse(added)["mcpServers"].toObject()["flipper"].toObject(), entry);
        QCOMPARE(AgentConfig::withJsonEntry(added, "mcpServers", "flipper", entry), added);

        auto before = parse(text);
        if(!before.contains("mcpServers")) before["mcpServers"] = QJsonObject();
        QCOMPARE(parse(AgentConfig::withoutJsonEntry(added, "mcpServers", "flipper")), before);
        // Not even the formatting changes
        if(QByteArray(QTest::currentDataTag()) == "others") QCOMPARE(AgentConfig::withoutJsonEntry(added, "mcpServers", "flipper"), text);
    }

    void brokenSettingsAreLeftAlone()
    {
        QVERIFY(AgentConfig::withJsonEntry("{\"a\": 1, // comment\n}", "mcpServers", "flipper", {{"command", "x"}}).isEmpty());
    }

    void tomlSettingsSurvive()
    {
        const QByteArray text("model = \"x\"\n\n[mcp_servers.flipper2]\ncommand = \"y\"\n");
        const auto added = AgentConfig::withTomlEntry(text, "flipper", "C:\\a b\\x.exe", {"mcp"});
        QCOMPARE(added, text + "[mcp_servers.flipper]\ncommand = \"C:\\\\a b\\\\x.exe\"\nargs = [\"mcp\"]\n");
        QCOMPARE(AgentConfig::withoutTomlEntry(added, "flipper"), text);
        QCOMPARE(AgentConfig::withoutTomlEntry(added + "[mcp_servers.flipper.env]\nA = \"1\"\n[z]\n", "flipper"), text + "[z]\n");
    }

    void onlyChatModelsAreListed()
    {
        const auto entry = [](const char *id, int created) { return QJsonObject {{"id", id}, {"created", created}}; };
        QCOMPARE(AiTools::chatModels({entry("gpt-4", 1), entry("text-embedding-3", 9), entry("gpt-5", 3), entry("a/b:batch", 9)}), QStringList({"gpt-5", "gpt-4"}));
        QCOMPARE(AiTools::chatModels({QJsonObject {{"id", "qwen3:8b"}}, QJsonObject {{"id", "a"}}}), QStringList({"qwen3:8b", "a"}));
    }

    void keysAndModelsOfAllProviders()
    {
        QVERIFY(AiTools::keyServer("xai-1").contains("//api.x.ai/"));
        QVERIFY(AiTools::keyServer("sk-or-v1-1").contains("//openrouter.ai/"));
        QCOMPARE(AiTools::keyServer("sk-123"), QString()); // Could be anyone's

        QCOMPARE(AiTools::defaultModel({"models/gemini-3.8-flash", "models/gemini-2.5-flash", "models/gemini-4-carbon"}), "models/gemini-3.8-flash");
        QCOMPARE(AiTools::defaultModel({"gpt-6.3-astra", "gpt-6.2-sol", "gpt-5.5"}), "gpt-6.2-sol");
        QCOMPARE(AiTools::defaultModel({"muse-spark-1.3", "muse-spark-1.1"}), "muse-spark-1.3");
        QCOMPARE(AiTools::defaultModel({"openai/gpt-6.2-sol", "anthropic/claude-sonnet-5.6"}), "anthropic/claude-sonnet-5.6");
        QCOMPARE(AiTools::defaultModel({"something"}), "something");
        QCOMPARE(AiTools::defaultModel({}), QString());
    }

    void webLinkEndsWhenTurnedOff()
    {
        WebLink link(1);
        QVERIFY(link.secret().isEmpty());
        link.start();
        const auto secret = link.secret();
        QCOMPARE(secret.size(), 32);
        QVERIFY(link.busy());
        link.stop();
        QVERIFY(link.secret().isEmpty() && link.url().isEmpty() && !link.busy());
        link.start();
        QVERIFY(link.secret() != secret); // An old address never works again
    }

    void webAddressIsFound()
    {
        const QByteArray banner("INF |  https://two-words-here.trycloudflare.com  |\n");
        QCOMPARE(WebLink::findAddress(banner), QString());
        QCOMPARE(WebLink::findAddress(banner + "INF Registered tunnel connection connIndex=0\n"), "https://two-words-here.trycloudflare.com");
        QCOMPARE(WebLink::findAddress("ERR https://api.trycloudflare.com/tunnel\nRegistered tunnel connection"), QString());
    }

    void signInTradesTheCodeForAKey()
    {
        QTcpServer provider;
        QVERIFY(provider.listen(QHostAddress::LocalHost));
        QByteArray received;
        connect(&provider, &QTcpServer::newConnection, this, [&]() {
            auto *socket = provider.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&received, socket]() {
                received += socket->readAll();
                if(received.endsWith('}')) {
                    socket->write("HTTP/1.1 200 OK\r\nContent-Length: 16\r\nConnection: close\r\n\r\n{\"key\":\"sk-or-\"}");
                    socket->disconnectFromHost();
                }
            });
        });

        OpenRouterSignIn signIn(QUrl(QStringLiteral("http://127.0.0.1:%1/api/v1").arg(provider.serverPort())));
        QSignalSpy finished(&signIn, &OpenRouterSignIn::finished);
        const QUrlQuery query(signIn.start());
        const QUrl callback(query.queryItemValue("callback_url", QUrl::FullyDecoded));

        const auto visit = [&](const QString &path) {
            QTcpSocket browser;
            browser.connectToHost(QHostAddress::LocalHost, callback.port());
            browser.write("GET " + path.toLatin1() + " HTTP/1.1\r\n\r\n");
            QByteArray answer;
            while(QTest::qWaitFor([&]() { return browser.bytesAvailable() > 0; }, 1000)) answer += browser.readAll();
            return answer;
        };

        QVERIFY(visit("/guess?code=evil").startsWith("HTTP/1.1 404"));
        QVERIFY(visit(callback.path() + "?code=abc").startsWith("HTTP/1.1 200"));
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(finished.first().first().toByteArray(), QByteArray("sk-or-"));

        const auto body = QJsonDocument::fromJson(received.mid(received.indexOf("\r\n\r\n") + 4)).object();
        QCOMPARE(body["code"].toString(), "abc");
        QCOMPARE(QCryptographicHash::hash(body["code_verifier"].toString().toLatin1(), QCryptographicHash::Sha256).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals),
                 query.queryItemValue("code_challenge").toLatin1());
    }
};

QTEST_GUILESS_MAIN(AiToolsTest)
#include "aitools_test.moc"
