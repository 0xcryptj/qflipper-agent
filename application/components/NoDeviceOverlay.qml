import QtQuick 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls 2.15

import Theme 1.0
import QFlipper 1.0

Item {
    id: overlay
    visible: opacity > 0

    // At the bottom, below the faces in the art
    readonly property int offsetY: Math.max(0, height - 396)

    Behavior on opacity {
        PropertyAnimation {
            easing.type: Easing.InOutQuad
            duration: 150
        }
    }

    Image {
        id: usbPlug

        x: Math.round(parent.width / 2) + 187
        y: 145 + offsetY

        source: "qrc:/assets/gfx/images/typec.svg"
        sourceSize: Qt.size(159, 37)
    }

    TextLabel {
        id: connectMsg
        anchors.horizontalCenter: parent.horizontalCenter
        y: 264 + offsetY

        color: Theme.color.lightorange2
        text: qsTr("Connect your Flipper")

        font.family: "Born2bSportyV2"
        font.pixelSize: 48
    }

    Image {
        id: spinner

        anchors.rightMargin: 31
        anchors.bottomMargin: 21

        anchors.right: overlay.right
        anchors.bottom: overlay.bottom

        source: "qrc:/assets/gfx/images/spinner.svg"
        sourceSize: Qt.size(24, 24)

        opacity: Backend.isQueryInProgress

        PropertyAnimation {
            target: spinner
            duration: 1500
            loops: Animation.Infinite
            property: "rotation"
            running: Backend.isQueryInProgress
            from: 0
            to: 360
        }

        Behavior on opacity {
            PropertyAnimation {
                easing.type: Easing.InOutQuad
                duration: 150
            }
        }
    }
}
