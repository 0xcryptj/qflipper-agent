import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.impl 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15

import QFlipper 1.0
import Theme 1.0

AbstractOverlay {
    id: overlay

    signal closeRequested

    // Whole zoom steps keep the pixels sharp
    readonly property int zoom: Math.max(4, Math.floor(Math.min((width - 294) / 128, (height - 140) / 64)))
    readonly property int extraWidth: 128 * (zoom - 4)
    readonly property int extraHeight: 64 * (zoom - 4)
    readonly property int groupX: Math.max(0, Math.round((width - 806 - extraWidth) / 2))
    readonly property int groupY: Math.max(0, Math.round((height - 396 - extraHeight) / 2))

    Rectangle {
        id: canvasBg
        anchors.fill: canvas
        anchors.margins: -11

        radius: 10
        color: Theme.color.screen
        border.color: Theme.color.mediumorange1
        border.width: 3
    }

    ScreenCanvas {
        id: canvas

        x: groupX + 38
        y: groupY + 32

        foregroundColor: "black"
        backgroundColor: Theme.color.screen
        zoomFactor: overlay.zoom
        frame: Backend.screenStreamer.screenFrame

        // Give the keyboard back to the keypad after typing in the chat
        TapHandler { onTapped: keypad.forceActiveFocus() }
    }

    RowLayout {
        id: buttonLayout
        x: canvasBg.x
        width: canvasBg.width
        spacing: 20

        anchors.top: canvasBg.bottom
        anchors.topMargin: 30

        Button {
            action: backAction

            icon.width: 24
            icon.height: 24
            icon.source: "qrc:/assets/gfx/symbolic/arrow-back.svg"
        }

        Item {
            Layout.fillWidth: true
        }

        Button {
            action: saveAction
            Layout.alignment: Qt.AlignRight

            icon.width: 20
            icon.height: 20
            icon.source: "qrc:/assets/gfx/symbolic/save-symbolic.svg"
        }
    }

    DirectionalKeypad {
        id: keypad

        x: groupX + 590 + extraWidth
        y: groupY + 52 + extraHeight / 2

        onInputEvent: function(key, type) {
            Backend.screenStreamer.sendInputEvent(key, type);
        }

        // Prevent focus loss, except to a text field
        onEnabledChanged: focus = enabled
        onActiveFocusChanged: if(!activeFocus) Qt.callLater(reclaimFocus)

        function reclaimFocus() {
            if(!(overlay.Window.activeFocusItem instanceof TextInput)) focus = enabled;
        }
    }

    IconImage {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 14

        color: Theme.color.lightorange2
        source: "qrc:/assets/gfx/symbolic/info-big.svg"
        sourceSize: Qt.size(32, 32)

        Control {
            anchors.fill: parent

            ToolTip {
                delay: 100
                timeout: -1
                visible: parent.hovered

                contentItem: Image {
                    source: "qrc:/assets/gfx/images/streaming-help%1.svg".arg(Qt.platform.os === "osx" ? "-mac" : "")
                    sourceSize: Qt.size(207, 102)
                }
            }
        }
    }

    Action {
        id: backAction
        text: qsTr("Back")
        enabled: overlay.enabled
        onTriggered: Backend.stopFullScreenStreaming()
    }

    Action {
        id: saveAction
        text: qsTr("Save Screenshot")
        shortcut: "Ctrl+S"
        enabled: overlay.enabled

        onTriggered: {
            // Keeps the picture from this moment, while the screen stays live
            canvas.hold();

            SystemFileDialog.accepted.connect(function() {
                const ext = SystemFileDialog.selectedNameFilter.match("\\.\\w+")[0];
                let strurl = SystemFileDialog.fileUrl.toString();

                if(!strurl.endsWith(ext)) {
                    strurl += ext;
                }

                canvas.saveHeldImage(Qt.resolvedUrl(strurl), 4);
            });

            const defaultName = "Screenshot-%1.png".arg(Qt.formatDateTime(new Date(), "yyyyMMdd-hhmmss"));
            SystemFileDialog.beginSaveFile(SystemFileDialog.PicturesLocation, ["PNG images (*.png)", "JPEG images (*.jpg)"], defaultName);
        }
    }

    Action {
        id: copyAction
        text: qsTr("Copy to clipboard")
        shortcut: StandardKey.Copy
        enabled: overlay.enabled
        onTriggered: canvas.copyToClipboard(4)
    }

}
