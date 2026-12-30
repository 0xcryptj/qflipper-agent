import QtQuick 2.15
import QtQuick.Window 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls 2.15

import Qt.labs.platform 1.1 as Pf

import Theme 1.0
import QFlipper 1.0

Item {
    id: mainWindow

    property alias controls: windowControls

    // Smallest usable size, without the logs
    readonly property int baseWidth: chatOpen ? 1210 : 874
    readonly property bool chatOpen: !chatPanel.collapsed
    readonly property int baseHeight: 500

    readonly property alias logsOpen: logButton.checked
    readonly property int logHeight: Math.max(200, Math.round(height * 0.28))

    readonly property bool isMaximized: Window.visibility === Window.Maximized || Window.visibility === Window.FullScreen

    readonly property int shadowSize: 16
    readonly property int shadowOffset: 4

    readonly property var deviceState: Backend.deviceState
    readonly property var deviceInfo: deviceState ? deviceState.info : undefined

    Component.onCompleted: {
        if(App.updateStatus === App.CanUpdate) {
            askForSelfUpdate();
        } else {
            App.updateStatusChanged.connect(askForSelfUpdate);
        }
    }

    anchors.fill: parent
    anchors.margins: isMaximized ? 0 : shadowSize
    anchors.topMargin: isMaximized ? 0 : shadowSize - shadowOffset
    anchors.bottomMargin: isMaximized ? 0 : shadowSize + shadowOffset

    Pf.Menu {
        Pf.MenuItem {
            text: qsTr("Check for updates")
            role: Pf.MenuItem.ApplicationSpecificRole
            shortcut: "Ctrl+U"
            onTriggered: App.checkForUpdates()
        }

        Pf.MenuItem {
            text: qsTr("Refresh firmware")
            role: Pf.MenuItem.ApplicationSpecificRole
            shortcut: "Ctrl+R"
            onTriggered: Backend.checkFirmwareUpdates()
        }
    }

    ConfirmationDialog {
        id: confirmationDialog
        radius: bg.radius
        parent: bg
    }

    SelfUpdateDialog {
        id: selfUpdateDialog
        radius: bg.radius
        parent: bg
    }

    WindowShadow {
        id: shadow
        anchors.fill: mainWindow
        anchors.margins: -mainWindow.shadowSize
        anchors.topMargin: -(mainWindow.shadowSize - mainWindow.shadowOffset)
        anchors.bottomMargin: -(mainWindow.shadowSize + mainWindow.shadowOffset)
        opacity: 0.75
    }

    Rectangle {
        id: blackBorder
        anchors.fill: parent
        anchors.margins: -1
        radius: bg.radius + 1
        opacity: 0.5
        color: "black"
    }

    Rectangle {
        id: bg
        radius: 10
        anchors.fill: parent

        color: "black"
        border.color: Theme.color.mediumorange3
        border.width: 2
    }

    WindowControls {
        id: windowControls
        closeEnabled: Backend.backendState <= ApplicationBackend.ScreenStreaming ||
                      Backend.backendState >= ApplicationBackend.Finished

        controlPath: "qrc:/assets/gfx/controls"

        anchors.top: mainWindow.top
        anchors.left: mainContent.left
        anchors.right: chatPanel.right
        anchors.bottom: mainContent.top

        anchors.topMargin: bg.border.width
    }

    GridBackground {
        id: mainContent

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: chatPanel.left
        anchors.bottom: footerLayour.top

        anchors.topMargin: 38
        anchors.leftMargin: 13
        anchors.rightMargin: 14
        anchors.bottomMargin: 13

        readonly property bool isReady: Backend.backendState === ApplicationBackend.Ready
        readonly property bool isWaiting: Backend.backendState === ApplicationBackend.WaitingForDevices

        artLeft: isReady && homeOverlay.isStacked ? 400 : 0
        artOpacity: isWaiting || artLeft ? 1 : 0.4

        TextLabel {
            id: versionLabel

            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 10
            anchors.rightMargin: 16

            color: Theme.color.lightorange2
            opacity: 0.5

            font.family: "ProggySquareTT"
            font.pixelSize: 16

            text: App.version

            // TODO: Implement copy version to clipboard
        }

        DeviceWidget {
            id: deviceWidget
            opacity: Backend.backendState !== ApplicationBackend.ScreenStreaming &&
                     Backend.backendState !== ApplicationBackend.ErrorOccured ? 1 : 0

            // 0 while centered, 1 when moved aside for the tabs
            property real aside: mainContent.isReady ? 1 : 0
            readonly property int centeredX: Math.round(mainContent.width / 2) - 187

            x: Math.round(centeredX + (homeOverlay.centerX - 180 - centeredX) * aside)
            y: (mainContent.isReady ? homeOverlay.heroY : mainContent.isWaiting ? noDeviceOverlay.offsetY : homeOverlay.offsetY) + 82

            Behavior on aside {
                PropertyAnimation {
                    easing.type: Easing.InOutQuad
                    duration: 350
                }
            }

            onScreenStreamRequested: Backend.startFullScreenStreaming()
        }

        NoDeviceOverlay {
            id: noDeviceOverlay
            anchors.fill: parent
            opacity: Backend.backendState === ApplicationBackend.WaitingForDevices ? 1 : 0
        }

        HomeOverlay {
            id: homeOverlay
            backgroundRect: bg
            anchors.fill: parent
            opacity: Backend.backendState === ApplicationBackend.Ready ? 1 : 0
        }

        UpdateOverlay {
            id: updateOverlay
            backgroundRect: bg
            anchors.fill: parent
            opacity: Backend.backendState > ApplicationBackend.ScreenStreaming &&
                     Backend.backendState < ApplicationBackend.Finished ? 1 : 0
        }

        FinishOverlay {
            id: finishOverlay
            backgroundRect: bg
            anchors.fill: parent
            opacity: Backend.backendState === ApplicationBackend.Finished ||
                     Backend.backendState === ApplicationBackend.ErrorOccured ? 1 : 0
        }

        StreamOverlay {
            id: streamOverlay
            anchors.fill: parent
            opacity: Backend.backendState === ApplicationBackend.ScreenStreaming ? 1 : 0
        }
    }

    ChatPanel {
        id: chatPanel

        anchors.top: mainContent.top
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        width: collapsed ? 40 : Math.max(376, Math.min(560, Math.round(mainWindow.width * 0.31)))

        anchors.rightMargin: 14
        anchors.bottomMargin: 10
    }

    RowLayout {
        id: footerLayour
        height: 42
        spacing: 15

        anchors.left: mainContent.left
        anchors.right: mainContent.right
        anchors.bottom: logView.top
        anchors.bottomMargin: logView.visible ? 14 : 0

        Button {
            id: logButton
            text: qsTr("LOGS")

            Layout.preferredWidth: 110
            Layout.fillHeight: true

            icon.source: checked ? "qrc:/assets/gfx/symbolic/arrow-up.svg" :
                                   "qrc:/assets/gfx/symbolic/arrow-down.svg"
            icon.width: 24
            icon.height: 24

            checkable: true

            Image {
                x: parent.width - width / 2 - 1
                y: -height / 2 + 1

                source: "qrc:/assets/gfx/images/alert-badge.svg"
                sourceSize: Qt.size(18, 18)

                visible: Logger.errorCount > 0 && !logButton.checked
            }

            onCheckedChanged: Logger.errorCount = 0
        }

        StatusBar {
            id: statusBar
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }

    TextView {
        id: logView
        visible: height > 0

        height: logsOpen ? logHeight - 28 : 0

        anchors.left: mainContent.left
        anchors.right: mainContent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: visible ? 28 : 14

        content.textFormat: TextArea.RichText
        content.text: Logger.logText

        menu: Menu {
            id: logMenu
            width: 170

            MenuItem {
                text: "Select all"
                onTriggered: logView.content.selectAll()
            }

            MenuItem {
                text: "Copy to clipboard"
                onTriggered: logView.content.copy()
            }

            MenuItem {
                text: "Browse all logs..."
                onTriggered: Qt.openUrlExternally(Logger.logsPath)
            }
        }
    }

    Text {
        id: fullLogButton
        visible: opacity
        opacity: logsOpen

        text: "<a href=\"#\">%1</a>".arg(qsTr("Open Full Log"))

        anchors.horizontalCenter: mainContent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 6

        font.pixelSize: 14
        font.family: "Share Tech"
        font.capitalization: Font.AllUppercase

        color: Theme.color.lightorange2
        linkColor: Theme.color.lightorange2

        onLinkActivated: Qt.openUrlExternally(Logger.logsFile)

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.NoButton
            cursorShape: Qt.PointingHandCursor
        }

        Behavior on opacity {
            PropertyAnimation {
                duration: 200
                easing.type: Easing.OutCubic
            }
        }
    }

    ResizeHandles {
        anchors.fill: parent
        visible: !isMaximized
    }

    function askForSelfUpdate() {
        if(App.updateStatus === App.CanUpdate) {
            selfUpdateDialog.open();
        }
    }
}
