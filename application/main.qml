import QtQuick 2.15
import QtQuick.Window 2.15

import QFlipper 1.0

import "components"

Window {
    id: root
    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.NoDropShadowWindowHint
    title: Qt.application.displayName

    readonly property int smallestHeight: mainWindow.baseHeight + mainWindow.shadowSize * 2
    readonly property int heightWithLogs: smallestHeight + 200
    // How much the window grew to make room for the logs
    property int logGrowth: 0

    width: Math.max(minimumWidth, Math.min(1400, Screen.desktopAvailableWidth * 0.9))
    height: Math.max(minimumHeight, Math.min(860, Screen.desktopAvailableHeight * 0.9))

    minimumWidth: mainWindow.baseWidth + mainWindow.shadowSize * 2
    minimumHeight: mainWindow.logsOpen ? heightWithLogs : smallestHeight

    color: "transparent"

    MainWindow {
        id: mainWindow

        // The window does not follow a larger minimum by itself everywhere
        onChatOpenChanged: if(!isMaximized) root.width = Math.max(root.width, root.minimumWidth)

        onLogsOpenChanged: {
            if(isMaximized) {
                logGrowth = 0;
            } else if(logsOpen) {
                logGrowth = Math.max(0, heightWithLogs - root.height);
                root.height += logGrowth;
            } else {
                root.height -= logGrowth;
                logGrowth = 0;
            }
        }
    }

    Component.onCompleted: {
        App.messageReceived.connect(root.alert);
        mainWindow.controls.minimizeRequested.connect(root.showMinimized);
        mainWindow.controls.maximizeRequested.connect(() => mainWindow.isMaximized ? root.showNormal() : root.showMaximized());
        mainWindow.controls.closeRequested.connect(Qt.quit);
    }
}
