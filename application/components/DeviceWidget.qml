import QtQuick 2.15
import QtQuick.Controls 2.15

import QFlipper 1.0
import Theme 1.0

Image {
    id: control

    signal screenStreamRequested

    readonly property var deviceState: Backend.deviceState

    visible: opacity > 0
    source: "qrc:/assets/gfx/images/flipper.svg"
    sourceSize: Qt.size(360, 156)

    Behavior on opacity {
        PropertyAnimation {
            easing.type: Easing.InOutQuad
            duration: 350
        }
    }

    AbstractButton {
        id: clickArea
        width: control.width
        height: control.height
        visible: screenCanvas.visible
        onClicked: control.screenStreamRequested()

        Accessible.name: qsTr("Open full screen")
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    // The drawn buttons work like the real ones
    Repeater {
        model: [
            { key: InputEvent.Up, x: 274.5, y: 35.5, name: qsTr("Up") },
            { key: InputEvent.Down, x: 274.5, y: 81.5, name: qsTr("Down") },
            { key: InputEvent.Left, x: 251.5, y: 58.5, name: qsTr("Left") },
            { key: InputEvent.Right, x: 297.5, y: 58.5, name: qsTr("Right") },
            { key: InputEvent.Ok, x: 274.5, y: 58.5, name: qsTr("OK") },
            { key: InputEvent.Back, x: 326.5, y: 82.5, name: qsTr("Back") }
        ]

        MouseArea {
            property bool isLong: false

            x: modelData.x - width / 2
            y: modelData.y - height / 2
            width: 23
            height: 23

            visible: screenCanvas.visible
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor

            Accessible.role: Accessible.Button
            Accessible.name: modelData.name

            function sendEvent(type) {
                Backend.screenStreamer.sendInputEvent(modelData.key, type);
            }

            onPressed: { isLong = false; sendEvent(InputEvent.Press); }
            onPressAndHold: { isLong = true; sendEvent(InputEvent.Long); }
            onCanceled: sendEvent(InputEvent.Release)
            onReleased: {
                if(!isLong) sendEvent(InputEvent.Short);
                sendEvent(InputEvent.Release);
            }

            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: Theme.color.hover
                opacity: parent.pressed ? 0.7 : parent.containsMouse ? 0.3 : 0
            }
        }
    }

    Rectangle {
        id: blueLed
        visible: !!deviceState && deviceState.isRecoveryMode

        x: 234
        y: 90

        width: 9
        height: width

        radius: Math.round(width / 2)
        color: Theme.color.lightblue
    }

    Image {
        id: defaultScreen

        x: 93
        y: 26

        source: deviceState && deviceState.isRecoveryMode ? "qrc:/assets/gfx/images/recovery.svg" :
                Backend.backendState === ApplicationBackend.Finished ? "qrc:/assets/gfx/images/success.svg" :
                                                                       "qrc:/assets/gfx/images/default.svg"
        sourceSize: Qt.size(128, 64)
    }

    ScreenCanvas {
        id: screenCanvas
        anchors.fill: defaultScreen
        visible: Backend.screenStreamer.isEnabled &&
                 Backend.backendState > ApplicationBackend.WaitingForDevices &&
                 Backend.backendState < ApplicationBackend.ScreenStreaming

        foregroundColor: Theme.color.screenInk
        backgroundColor: Theme.color.screen

        frame: Backend.screenStreamer.screenFrame
    }

    // Around the screen, so that nothing ever covers the live picture
    Rectangle {
        x: 86
        y: 19

        width: 142
        height: 79
        radius: 6

        visible: screenCanvas.visible
        color: "transparent"
        border.color: Theme.color.hover
        border.width: 2
        opacity: clickArea.hovered ? clickArea.down ? 0.7 : 1 : 0

        Behavior on opacity { NumberAnimation { duration: 150 } }
    }
}
