import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.impl 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15

import Theme 1.0
import QFlipper 1.0

FocusScope {
    id: panel

    readonly property bool needsApproval: Chat.approval.summary !== undefined
    readonly property bool isLocal: /^https?:\/\/(127\.0\.0\.1|localhost|\[::1\])([:\/]|$)/.test(Chat.serverUrl)

    readonly property var examples: [
        qsTr("What's saved on my Flipper?"),
        qsTr("Which firmware am I running?"),
        qsTr("Install the Marauder app"),
        qsTr("Find TV remotes on GitHub"),
        qsTr("Write a Bad USB script"),
        qsTr("Flash my ESP32 board")
    ]

    // First match wins, as names such as deepseek-r1-distill-llama contain several
    readonly property var logos: [
        [/cursor/i, "cursor"], [/grok ?bot/i, "grokbot"], [/windsurf|devin/i, "windsurf"], [/lm studio/i, "lmstudio"], [/antigravity/i, "antigravity"],
        [/claude|opus|sonnet|haiku|fable/i, "claude"], [/deepseek/i, "deepseek"], [/hermes/i, "nousresearch"], [/qwen|qwq/i, "qwen"],
        [/gemma/i, "gemma"], [/gemini/i, "gemini"], [/mistral|mixtral|devstral|ministral|codestral|magistral/i, "mistral"],
        [/gpt|codex|openai|^o\d/i, "openai"], [/grok/i, "grok"], [/muse/i, "muse"], [/kimi|moonshot/i, "kimi"], [/glm/i, "zhipu"], [/\bphi/i, "microsoft"],
        [/command-|cohere/i, "cohere"], [/nemotron|nvidia/i, "nvidia"], [/llama/i, "meta"]
    ]

    function logo(name, fallback) {
        const match = logos.find(entry => entry[0].test(name));
        return "qrc:/assets/gfx/ai/%1.svg".arg(match ? match[1] : fallback);
    }

    readonly property string keyHelp: qsTr("Sign in on the page that opens, make a key and copy it. You pay the provider for what you use.")

    readonly property var providers: [
        {name: qsTr("On this computer, free"), logo: "ollama", url: "", help: qsTr("Private and free. Install Ollama, then come back here.")},
        {name: qsTr("All in one: OpenRouter"), logo: "openrouter", url: "https://openrouter.ai/api/v1", keys: "sign-in", action: qsTr("Sign in"),
         help: qsTr("One sign-in for Claude, ChatGPT, Grok, Muse, Gemini and more. No key needed, you pay for what you use.")},
        {name: "Claude", logo: "claude", url: "https://api.anthropic.com/v1", keys: "https://platform.claude.com/settings/keys", help: keyHelp},
        {name: "ChatGPT", logo: "openai", url: "https://api.openai.com/v1", keys: "https://platform.openai.com/api-keys", help: keyHelp},
        {name: "Grok", logo: "grok", url: "https://api.x.ai/v1", keys: "https://console.x.ai", help: keyHelp},
        {name: "Muse", logo: "muse", url: "https://api.meta.ai/v1", keys: "https://dev.meta.ai", help: keyHelp},
        {name: "Gemini", logo: "gemini", url: "https://generativelanguage.googleapis.com/v1beta/openai", keys: "https://aistudio.google.com/apikey", help: keyHelp},
        {name: "DeepSeek", logo: "deepseek", url: "https://api.deepseek.com/v1", keys: "https://platform.deepseek.com/api_keys", help: keyHelp},
        {name: "Mistral", logo: "mistral", url: "https://api.mistral.ai/v1", keys: "https://console.mistral.ai/api-keys", help: keyHelp},
        {name: "Kimi", logo: "kimi", url: "https://api.moonshot.ai/v1", keys: "https://platform.moonshot.ai/console/api-keys", help: keyHelp},
        {name: qsTr("Something else"), logo: "mcp", url: "", help: qsTr("Any server that works like OpenAI's. Enter its address, and a key if it needs one.")}
    ]

    // Something else was chosen, but there is no address yet
    property bool isOther: false
    readonly property bool isListed: isBuiltIn || providers.some(entry => entry.url && entry.url === Chat.serverUrl)
    // Ollama and LM Studio
    readonly property bool isBuiltIn: /^http:\/\/127\.0\.0\.1:(11434|1234)\/v1$/.test(Chat.serverUrl)
    readonly property var provider: isOther || !isListed ? providers[providers.length - 1] : isBuiltIn ? providers[0] :
                                    providers.find(entry => entry.url === Chat.serverUrl)

    // The hosted ones are not a choice while only local AI is allowed
    readonly property var choices: Chat.localOnly ? [providers[0], providers[providers.length - 1]] : providers

    property bool collapsed: false
    // Shows how to connect an AI in place of the chat
    property bool isSetup: false

    function showChat() {
        isSetup = false;
        input.forceActiveFocus();
    }

    Keys.onEscapePressed: if(isSetup) showChat()

    // AI apps on this computer the user has not been asked about yet
    readonly property var newApps: AgentApps.apps.filter(app => !app.asked)

    Connections {
        target: Chat

        // Nothing to talk to yet
        function onModelsChanged() {
            if(Chat.models.length === 0 && !AgentApps.apps.some(app => app.connected)) {
                panel.isSetup = true;
            }
        }

        function onMessagesChanged() { shown.sync(); }

        // The question must not wait behind the window of the agent that caused it
        function onApprovalChanged() {
            const win = panel.Window.window;
            if(panel.needsApproval) { panel.collapsed = false; panel.isSetup = false; }
            if(panel.needsApproval && Chat.agent && win && !win.active) {
                win.show();
                win.raise();
                win.alert(0);
            }
        }
    }

    property bool isWorking: Chat.busy
    property int workingSeconds: 0

    onIsWorkingChanged: workingSeconds = 0

    // Agents work in many short steps, without this the line would flicker between them
    Timer {
        id: agentPause
        interval: 3000
        onTriggered: panel.isWorking = Chat.busy
    }

    Timer {
        interval: 1000
        repeat: true
        running: panel.isWorking && !panel.needsApproval
        onTriggered: ++panel.workingSeconds
    }

    Connections {
        target: Chat

        function onBusyChanged() {
            if(!Chat.busy && Chat.agent) return agentPause.restart();
            agentPause.stop();
            panel.isWorking = Chat.busy;
        }
    }

    // The dots that command line agents spin, drawn as not every font has them
    component Spinner: Grid {
        id: spinner

        readonly property var frames: [0x0b, 0x19, 0x39, 0x38, 0x3c, 0x34, 0x26, 0x27, 0x07, 0x0f]
        property int frame: 0

        rows: 3
        flow: Grid.TopToBottom
        spacing: 2

        Repeater {
            model: 6

            Rectangle {
                width: 4
                height: 4
                color: Theme.color.lightorange2
                opacity: spinner.frames[spinner.frame] >> index & 1 ? 1 : 0.15
            }
        }

        Timer {
            interval: 80
            repeat: true
            running: spinner.visible
            onTriggered: spinner.frame = (spinner.frame + 1) % spinner.frames.length
        }
    }

    Connections {
        target: panel.Window.window

        function onActiveChanged() {
            if(!target.active) return;
            AgentApps.refresh();
            // Something may have been installed in the meantime
            if(panel.isBuiltIn && Chat.models.length === 0 && !Chat.busy) Chat.refreshModels();
        }
    }

    function submit() {
        if(!Chat.busy && input.text.trim()) {
            Chat.send(input.text);
            list.toEnd();
            input.clear();
        }
    }

    SmallButton {
        id: expandButton

        anchors.fill: parent
        visible: panel.collapsed
        Accessible.name: qsTr("Show the chat")
        onClicked: { panel.collapsed = false; input.forceActiveFocus(); }

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 14

            IconImage {
                Layout.alignment: Qt.AlignHCenter
                source: "qrc:/assets/gfx/symbolic/arrow-back-small.svg"
                sourceSize: Qt.size(8, 14)
                color: expandButton.hovered ? Theme.color.hover : Theme.color.lightorange2
            }

            Repeater {
                model: qsTr("CHAT").split("")

                ChatText {
                    Layout.alignment: Qt.AlignHCenter
                    color: expandButton.hovered ? Theme.color.hover : Theme.color.lightorange2
                    text: modelData
                }
            }
        }

        Spinner {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 16
            visible: panel.isWorking
        }
    }

    ColumnLayout {
        anchors.fill: parent
        visible: !panel.collapsed
        spacing: 10

        RowLayout {
            spacing: 6
            Layout.fillWidth: true

            LogoComboBox {
                id: modelBox

                Layout.fillWidth: true

                model: Chat.models
                logo: name => panel.logo(name, name === Chat.agent ? "mcp" : "ollama")
                isActive: !!Chat.agent
                // Whoever is in control: an outside agent, or the chat's own model
                displayText: Chat.agent || Chat.model || qsTr("No AI yet")
                currentIndex: Chat.models.indexOf(Chat.model)
                enabled: !Chat.busy && Chat.models.length > 0

                Accessible.name: qsTr("AI model")
                onActivated: function(index) { Chat.model = Chat.models[index]; }
            }

            SmallButton {
                text: panel.isSetup ? qsTr("Chat") : qsTr("Setup")
                font.pixelSize: 22
                Layout.preferredWidth: 62
                highlighted: panel.isSetup
                onClicked: panel.isSetup ? panel.showChat() : panel.isSetup = true
            }

            SmallButton {
                text: qsTr("Clear")
                font.pixelSize: 22
                Layout.preferredWidth: 62
                enabled: Chat.messages.length > 0
                onClicked: Chat.clear()
            }

            SmallButton {
                Layout.preferredWidth: 34
                icon.source: "qrc:/assets/gfx/symbolic/arrow-forward-small.svg"
                icon.width: 8
                icon.height: 14
                Accessible.name: qsTr("Hide the chat")
                onClicked: panel.collapsed = true
            }
        }

        // Everything about which AI is used, in place of the chat
        ColumnLayout {
            visible: panel.isSetup
            spacing: 10
            Layout.fillWidth: true
            Layout.fillHeight: true

            SmallButton {
                Layout.fillWidth: true
                text: qsTr("Back to chat")
                font.pixelSize: 22
                highlighted: true
                icon.source: "qrc:/assets/gfx/symbolic/arrow-back-small.svg"
                icon.width: 8
                icon.height: 14
                onClicked: panel.showChat()
            }

            Flickable {
                id: setupView

                Layout.fillWidth: true
                Layout.fillHeight: true

                clip: true
                contentWidth: width
                contentHeight: setupContent.implicitHeight
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: ScrollBar { policy: setupView.contentHeight > setupView.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }

                ColumnLayout {
                    id: setupContent

                    width: setupView.width - 14
                    spacing: 10

                    ColumnLayout {
                        id: setup

                        spacing: 6
                        Layout.fillWidth: true

                        ChatText {
                            Layout.fillWidth: true
                            text: qsTr("Which AI should this chat use?")
                        }

                        LogoComboBox {
                            id: providerBox

                            Layout.fillWidth: true
                            model: panel.choices.map(entry => entry.name)
                            logo: name => "qrc:/assets/gfx/ai/%1.svg".arg(panel.providers.find(entry => entry.name === name).logo)
                            currentIndex: panel.choices.indexOf(panel.provider)
                            enabled: !Chat.busy

                            Accessible.name: qsTr("AI provider")
                            onActivated: function(index) {
                                const entry = panel.choices[index];
                                panel.isOther = !entry.url && index > 0;
                                keyField.clear();

                                if(index === 0) {
                                    Chat.useThisComputer();
                                } else if(entry.url) {
                                    Chat.chooseServer(entry.url);
                                }
                                // The choice of the user has cut the binding
                                currentIndex = Qt.binding(() => panel.choices.indexOf(panel.provider));
                            }
                        }

                        ChatText {
                            Layout.fillWidth: true
                            font.pixelSize: 14
                            text: panel.isOther && panel.isListed ? panel.provider.help : Chat.setupStatus || (Chat.models.length > 0 ? qsTr("Ready. Ask your Flipper anything below.") : panel.provider.help)
                        }

                        // One button for the next step
                        SmallButton {
                            Layout.fillWidth: true
                            font.pixelSize: 20
                            highlighted: true

                            readonly property bool isFree: panel.provider === panel.providers[0]
                            visible: Chat.models.length === 0 && (isFree ? !Chat.downloading : !!panel.provider.keys)

                            text: !isFree ? panel.provider.action || qsTr("1. Get your key") :
                                  Chat.needsModel ? qsTr("Download a free AI (3 GB)") : qsTr("Get Ollama")

                            onClicked: {
                                if(!isFree && panel.provider.keys === "sign-in") {
                                    Chat.signIn();
                                } else if(isFree && Chat.needsModel) {
                                    Chat.downloadModel();
                                } else {
                                    Qt.openUrlExternally(isFree ? "https://ollama.com/download" : panel.provider.keys);
                                }
                            }
                        }

                        TextField {
                            id: serverField

                            visible: panel.provider === panel.providers[panel.providers.length - 1]
                            Layout.fillWidth: true
                            text: panel.isOther && panel.isListed ? "" : Chat.serverUrl
                            placeholderText: "https://example.com/v1"
                            placeholderTextColor: Theme.color.mediumorange1
                            selectByMouse: true

                            font.pixelSize: 14
                            font.family: "Share Tech Mono"
                            color: Theme.color.lightorange2
                            selectionColor: Theme.color.lightorange2
                            selectedTextColor: Theme.color.darkorange1

                            Accessible.name: qsTr("AI server address")
                            onEditingFinished: if(text.trim()) Chat.chooseServer(text)

                            background: Rectangle {
                                radius: 5
                                color: "black"
                                border.width: serverField.activeFocus ? 2 : 1
                                border.color: serverField.activeFocus ? Theme.color.lightorange2 : Theme.color.mediumorange1
                            }
                        }

                        RowLayout {
                            spacing: 6
                            visible: panel.provider !== panel.providers[0]
                            Layout.fillWidth: true

                            TextField {
                                id: keyField

                                Layout.fillWidth: true
                                echoMode: TextInput.Password
                                placeholderText: Chat.models.length > 0 ? qsTr("Paste a new key to change it") : panel.provider.keys === "sign-in" ? qsTr("Or paste a key") : panel.isOther ? qsTr("Key, if it needs one") : qsTr("2. Paste it here")
                                placeholderTextColor: Theme.color.mediumorange1
                                selectByMouse: true

                                font.pixelSize: 14
                                font.family: "Share Tech Mono"
                                color: Theme.color.lightorange2
                                selectionColor: Theme.color.lightorange2
                                selectedTextColor: Theme.color.darkorange1

                                Accessible.name: qsTr("API key")
                                onAccepted: { Chat.useKey(text); clear(); panel.isOther = false; }

                                background: Rectangle {
                                    radius: 5
                                    color: "black"
                                    border.width: keyField.activeFocus ? 2 : 1
                                    border.color: keyField.activeFocus ? Theme.color.lightorange2 : Theme.color.mediumorange1
                                }
                            }

                            SmallButton {
                                text: qsTr("Connect")
                                font.pixelSize: 20
                                enabled: !!keyField.text.trim()
                                onClicked: keyField.accepted()
                            }
                        }
                    }

                    ChatText {
                        Layout.fillWidth: true
                        Layout.topMargin: 10
                        text: Chat.localOnly ? qsTr("\"Local AI only\" is on, so your AI apps cannot use the Flipper. Turn it off below the chat.") : qsTr("Your AI apps")
                    }

                    ColumnLayout {
                        id: appList

                        function copy(text, message) {
                            clipboard.text = text;
                            clipboard.selectAll();
                            clipboard.copy();
                            copied = message;
                        }

                        property string copied
                        property bool isAskingWeb: false

                        visible: !Chat.localOnly
                        spacing: 6
                        Layout.fillWidth: true

                        ChatText {
                            Layout.fillWidth: true
                            visible: AgentApps.apps.length > 0
                            text: qsTr("These apps can use your Flipper if you connect them. You approve every change here.")
                        }

                        ChatText {
                            Layout.fillWidth: true
                            visible: AgentApps.apps.length === 0
                            text: qsTr("No AI apps found on this computer. This works with Claude, ChatGPT, Codex, Grok, Cursor, Gemini, LM Studio and others.")
                        }

                        Repeater {
                            model: AgentApps.apps

                            RowLayout {
                                spacing: 8
                                enabled: !AgentApps.current

                                IconImage {
                                    source: panel.logo(modelData.name, "mcp")
                                    sourceSize: Qt.size(18, 18)
                                    color: Theme.color.lightorange2
                                }

                                ChatText {
                                    Layout.fillWidth: true
                                    text: modelData.name
                                }

                                SmallButton {
                                    text: AgentApps.current === modelData.id ? qsTr("Wait...") : modelData.connected ? qsTr("Disconnect") : qsTr("Connect")
                                    font.pixelSize: 20
                                    Accessible.name: "%1 %2".arg(text).arg(modelData.name)
                                    onClicked: modelData.connected ? AgentApps.disconnectApp(modelData.id) : AgentApps.connectApp(modelData.id)
                                }
                            }
                        }

                        SmallButton {
                            Layout.fillWidth: true
                            text: qsTr("Another app on this computer")
                            font.pixelSize: 20
                            onClicked: appList.copy(AgentApps.manualConfig, qsTr("Copied. Paste it in the MCP settings of your app."))
                        }

                        // AI that runs in the cloud cannot be found here, and cannot reach this computer on its own
                        SmallButton {
                            visible: !WebLink.url && !WebLink.busy && !appList.isAskingWeb
                            Layout.fillWidth: true
                            text: qsTr("Grok Bot, Muse or a website")
                            font.pixelSize: 20
                            onClicked: { appList.copied = ""; appList.isAskingWeb = true; }
                        }

                        ChatText {
                            Layout.fillWidth: true
                            visible: appList.isAskingWeb
                            text: qsTr("These run on the internet, so they need a private web link to your Flipper. Open one through Cloudflare?\n\nWhoever has the link can read your Flipper's files and screen. You still approve every change here. It ends when you turn it off or close this app.")
                        }

                        RowLayout {
                            visible: appList.isAskingWeb
                            spacing: 8

                            SmallButton {
                                text: qsTr("Yes")
                                font.pixelSize: 20
                                highlighted: true
                                onClicked: { appList.isAskingWeb = false; WebLink.start(); }
                            }

                            SmallButton {
                                text: qsTr("No")
                                font.pixelSize: 20
                                onClicked: appList.isAskingWeb = false
                            }
                        }

                        ChatText {
                            Layout.fillWidth: true
                            visible: !!text
                            text: WebLink.url ? qsTr("Your web link is on. Paste this message in a chat with Grok Bot or Muse. Other sites want only the link, under custom connectors.") : WebLink.status
                        }

                        RowLayout {
                            visible: !!WebLink.url
                            spacing: 6
                            Layout.fillWidth: true

                            SmallButton {
                                Layout.fillWidth: true
                                text: qsTr("Copy message")
                                font.pixelSize: 20
                                highlighted: true
                                onClicked: appList.copy(qsTr("Add a custom MCP connector called Flipper Zero. Transport: Streamable HTTP. URL: %1 It needs no sign-in, the link itself is the password, so keep it private. When it is connected, tell me my Flipper's name.").arg(WebLink.url),
                                                        qsTr("Copied. Paste it in a chat with your AI."))
                            }

                            SmallButton {
                                Layout.fillWidth: true
                                text: qsTr("Copy link")
                                font.pixelSize: 20
                                onClicked: appList.copy(WebLink.url, qsTr("Copied. It changes every time you turn it on."))
                            }
                        }

                        ChatText {
                            Layout.fillWidth: true
                            font.pixelSize: 14
                            visible: !!appList.copied
                            text: appList.copied
                        }

                        TextEdit {
                            id: clipboard
                            visible: false
                            textFormat: TextEdit.PlainText
                        }
                    }

                    ChatText {
                        Layout.fillWidth: true
                        font.pixelSize: 14
                        visible: !!text
                        text: Agents.url ? AgentApps.status : qsTr("Another program is using the port AI apps connect to. Close it and restart this app.")
                    }
                }
            }
        }

        ColumnLayout {
            visible: !panel.isSetup
            spacing: 10
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Yes or no, once for every app and one at a time
            ColumnLayout {
                id: question

                readonly property var app: panel.newApps[0] || {id: "", name: ""}

                visible: !Chat.localOnly && panel.newApps.length > 0
                enabled: !AgentApps.current
                spacing: 6
                Layout.fillWidth: true

                RowLayout {
                    spacing: 8

                    IconImage {
                        source: panel.logo(question.app.name, "mcp")
                        sourceSize: Qt.size(18, 18)
                        color: Theme.color.lightorange2
                    }

                    ChatText {
                        Layout.fillWidth: true
                        text: qsTr("Let %1 use your Flipper? You still approve every change here.").arg(question.app.name)
                    }
                }

                RowLayout {
                    spacing: 8

                    SmallButton {
                        text: AgentApps.current ? qsTr("Wait...") : qsTr("Yes")
                        font.pixelSize: 20
                        highlighted: true
                        Accessible.name: "%1 %2".arg(text).arg(question.app.name)
                        onClicked: AgentApps.connectApp(question.app.id)
                    }

                    SmallButton {
                        text: qsTr("No")
                        font.pixelSize: 20
                        Accessible.name: "%1 %2".arg(text).arg(question.app.name)
                        onClicked: AgentApps.dismiss(question.app.id)
                    }
                }
            }

            RowLayout {
                visible: !!WebLink.url || WebLink.busy
                Layout.fillWidth: true

                ChatText {
                    Layout.fillWidth: true
                    color: Theme.color.lightred1
                    text: WebLink.busy ? qsTr("Web link is not ready yet") : qsTr("Web link is on")
                }

                SmallButton {
                    text: qsTr("Turn off")
                    font.pixelSize: 20
                    onClicked: { WebLink.stop(); appList.copied = ""; }
                }
            }

            ChatText {
                Layout.fillWidth: true
                visible: !panel.isLocal && Chat.models.length > 0
                color: Theme.color.lightred1
                text: qsTr("Files and screens the AI reads are sent to %1").arg(Chat.serverUrl)
            }

            // Filled from the messages instead of showing them directly, which would start at the top again with every new one
            ListModel {
                id: shown

                function sync() {
                    const all = Chat.messages;
                    if(all.length < count) clear();
                    for(let i = count; i < all.length; ++i) append({role: all[i].role, text: all[i].text});
                }

                Component.onCompleted: sync()
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: list

                    // Stays where the user scrolled to, and goes on at the end otherwise
                    property bool isFollowing: true

                    function toEnd() {
                        isFollowing = true;
                        Qt.callLater(positionViewAtEnd);
                    }

                    function scrollBy(distance) {
                        contentY = Math.max(originY, Math.min(contentY + distance, originY + Math.max(0, contentHeight - height)));
                        isFollowing = atYEnd;
                    }

                    anchors.fill: parent
                    clip: true
                    spacing: 10
                    model: shown
                    boundsBehavior: Flickable.StopAtBounds

                    ScrollBar.vertical: ScrollBar {
                        id: listBar
                        policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                    }

                    onContentYChanged: if(moving || listBar.pressed) isFollowing = atYEnd
                    onContentHeightChanged: if(isFollowing) toEnd()
                    onHeightChanged: if(isFollowing) toEnd()

                    delegate: Item {
                        readonly property bool isUser: model.role === "user"
                        readonly property bool isTool: model.role === "tool"
                        readonly property int inset: isUser ? 10 : 0

                        width: ListView.view.width - 14
                        height: messageText.implicitHeight + inset * 2

                        Rectangle {
                            anchors.fill: parent
                            visible: isUser
                            radius: 6
                            color: Theme.color.darkorange1
                        }

                        ChatText {
                            id: messageText

                            x: inset
                            y: inset
                            width: parent.width - inset * 2

                            text: isTool ? "> " + model.text : model.text
                            font.pixelSize: isTool ? 14 : 16
                            color: model.role === "error" ? Theme.color.lightred1 :
                                   isTool ? Theme.color.mediumorange1 : Theme.color.lightorange2
                        }
                    }

                    header: list.count === 0 ? examplesColumn : null
                }

                Component {
                    id: examplesColumn

                    Column {
                        width: ListView.view ? ListView.view.width - 14 : 0
                        spacing: 8

                        ChatText {
                            width: parent.width
                            bottomPadding: 6
                            text: qsTr("Tell your Flipper what to do. You approve every action that changes it.")
                        }

                        Repeater {
                            model: panel.examples

                            SmallButton {
                                text: modelData
                                font.family: "Share Tech"
                                font.pixelSize: 16
                                font.capitalization: Font.MixedCase
                                onClicked: { input.text = modelData; input.forceActiveFocus(); }
                            }
                        }
                    }
                }

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 6
                    width: latestButton.width
                    height: latestButton.height
                    visible: !list.isFollowing && list.count > 0
                    radius: 5
                    color: "black"

                    SmallButton {
                        id: latestButton
                        text: qsTr("Latest")
                        font.pixelSize: 20
                        highlighted: true
                        onClicked: list.toEnd()
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: panel.isWorking && !panel.needsApproval
                spacing: 10

                Spinner {}

                ChatText {
                    Layout.fillWidth: true
                    text: Chat.progress || (Chat.agent ? qsTr("%1 is working").arg(Chat.agent) : qsTr("Thinking"))
                }

                ChatText {
                    color: Theme.color.mediumorange1
                    text: panel.workingSeconds < 60 ? qsTr("%1s").arg(panel.workingSeconds) :
                          qsTr("%1m %2s").arg(Math.floor(panel.workingSeconds / 60)).arg(panel.workingSeconds % 60)
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: approvalLayout.implicitHeight + 20

                visible: panel.needsApproval
                radius: 6
                color: "black"
                border.width: 2
                border.color: Theme.color.lightorange2

                ColumnLayout {
                    id: approvalLayout

                    x: 10
                    y: 10
                    width: parent.width - 20
                    spacing: 8

                    ChatText {
                        Layout.fillWidth: true
                        text: Chat.approval.summary || ""
                    }

                    ScrollView {
                        id: detailView

                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(detailText.implicitHeight, 120)

                        clip: true
                        contentWidth: availableWidth
                        visible: !!Chat.approval.detail

                        ChatText {
                            id: detailText
                            width: detailView.availableWidth - 14
                            font.pixelSize: 14
                            color: Theme.color.mediumorange1
                            text: Chat.approval.detail || ""
                        }
                    }

                    RowLayout {
                        spacing: 8

                        SmallButton {
                            text: qsTr("Allow")
                            highlighted: true
                            font.pixelSize: 24
                            onClicked: Chat.answerApproval(true)
                        }

                        SmallButton {
                            text: qsTr("Decline")
                            font.pixelSize: 24
                            onClicked: Chat.answerApproval(false)
                        }
                    }
                }
            }

            RowLayout {
                spacing: 6
                Layout.fillWidth: true

                ScrollView {
                    focus: true
                    clip: true
                    padding: 2 // The border
                    contentWidth: availableWidth
                    Layout.fillWidth: true
                    // Grows with the text up to a third of the chat, then scrolls
                    Layout.preferredHeight: Math.max(42, Math.min(input.implicitHeight + 4, panel.height / 3))

                    background: Rectangle {
                        radius: 5
                        color: "black"
                        border.width: 2
                        border.color: input.activeFocus ? Theme.color.lightorange2 : Theme.color.mediumorange1
                    }

                    TextArea {
                        id: input

                        focus: true
                        selectByMouse: true
                        wrapMode: TextArea.Wrap
                        placeholderText: qsTr("Message your Flipper")
                        placeholderTextColor: Theme.color.mediumorange1

                        padding: 8
                        rightPadding: 14
                        verticalAlignment: TextArea.AlignVCenter

                        font.pixelSize: 16
                        font.family: "Share Tech Mono"
                        font.letterSpacing: -1
                        color: Theme.color.lightorange2
                        selectionColor: Theme.color.lightorange2
                        selectedTextColor: Theme.color.darkorange1

                        Accessible.name: placeholderText
                        background: null

                        Keys.onPressed: function(event) {
                            const isEnter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                            const pages = {[Qt.Key_PageUp]: -0.8, [Qt.Key_PageDown]: 0.8, [Qt.Key_Up]: -0.2, [Qt.Key_Down]: 0.2}[event.key];
                            const isArrow = event.key === Qt.Key_Up || event.key === Qt.Key_Down;

                            if(isEnter && !(event.modifiers & Qt.ShiftModifier)) {
                                panel.submit();
                                event.accepted = true;
                            } else if(pages && !(isArrow && lineCount > 1)) {
                                list.scrollBy(pages * list.height);
                                event.accepted = true;
                            }
                        }
                    }
                }

                Button {
                    text: Chat.busy ? qsTr("Stop") : qsTr("Send")
                    enabled: Chat.busy || input.text.trim()
                    Layout.preferredWidth: 76
                    Layout.alignment: Qt.AlignBottom
                    onClicked: {
                        if(!Chat.busy) return panel.submit();
                        Chat.stop();
                        panel.isWorking = false;
                    }
                }
            }

            Switch {
                text: qsTr("Allow everything until I close the app")
                checked: Chat.autoApprove
                onToggled: Chat.autoApprove = checked
            }

            Switch {
                text: qsTr("Local AI only, no online AI or other apps")
                checked: Chat.localOnly
                onToggled: {
                    Chat.localOnly = checked;
                    if(checked) WebLink.stop();
                }
            }
        }
    }
}
