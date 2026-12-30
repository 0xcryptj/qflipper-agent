import QtQuick 2.15

import Theme 1.0

Rectangle {
    id: container

    // The art goes to the right of this
    property int artLeft: 0
    property real artOpacity: 1

    radius: 4
    border.width: 2
    border.color: Theme.color.mediumorange3

    gradient: Gradient {
        GradientStop { position: 0; color: "#000000" }
        GradientStop { position: 1; color: "#2a0508" }
    }

    Item {
        anchors.fill: parent
        anchors.margins: container.border.width
        clip: true

        TextArt {
            opacity: container.artOpacity

            anchors.fill: parent
            anchors.margins: 6
            anchors.leftMargin: container.artLeft + 6
        }

        Rectangle {
            id: scanline
            width: parent.width
            height: 220
            gradient: Gradient {
                GradientStop { position: 0; color: "#00ff2e2e" }
                GradientStop { position: 0.98; color: "#12ff2e2e" }
                GradientStop { position: 1; color: "#00ff2e2e" }
            }

            NumberAnimation on y {
                duration: 6000
                from: -scanline.height
                to: container.height
                loops: Animation.Infinite
            }
        }
    }

    // Corner brackets
    Repeater {
        model: 4

        Item {
            readonly property bool isRight: index % 2
            readonly property bool isBottom: index > 1

            width: 22
            height: 22
            x: isRight ? container.width - width : 0
            y: isBottom ? container.height - height : 0

            Rectangle { width: parent.width; height: 3; y: isBottom ? parent.height - height : 0; color: Theme.color.lightorange2 }
            Rectangle { width: 3; height: parent.height; x: isRight ? parent.width - width : 0; color: Theme.color.lightorange2 }
        }
    }
}
