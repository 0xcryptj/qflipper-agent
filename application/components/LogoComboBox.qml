import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Controls.impl 2.15
import QtQuick.Layouts 1.15

import Theme 1.0

ComboBox {
    id: control

    // Tells which icon belongs to an entry
    property var logo
    // Not dimmed, even if there is nothing to choose
    property bool isActive: false

    implicitHeight: 34

    font.family: "Share Tech Mono"
    font.pixelSize: 14
    font.capitalization: Font.MixedCase

    // The styled one does not shorten long names
    contentItem: RowLayout {
        readonly property color color: control.down ? Theme.color.darkorange1 :
                                       control.hovered && control.enabled ? Theme.color.hover :
                                       control.enabled || control.isActive ? Theme.color.lightorange2 : Theme.color.mediumorange1
        spacing: 8

        IconImage {
            Layout.leftMargin: 8
            visible: control.isActive || control.currentIndex >= 0
            source: visible ? control.logo(control.displayText) : ""
            sourceSize: Qt.size(18, 18)
            color: parent.color
        }

        ChatText {
            Layout.fillWidth: true
            leftPadding: control.isActive || control.currentIndex >= 0 ? 0 : 10
            rightPadding: 14
            wrapMode: Text.NoWrap
            elide: Text.ElideMiddle
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 14
            color: parent.color
            text: control.displayText
        }
    }

    delegate: ItemDelegate {
        width: ListView.view.width
        text: modelData
        font: control.font
        highlighted: control.highlightedIndex === index

        icon.source: control.logo(modelData)
        icon.width: 18
        icon.height: 18
        icon.color: highlighted ? Theme.color.hover : Theme.color.lightorange2

        palette.text: highlighted ? Theme.color.hover : Theme.color.lightorange2
        palette.highlightedText: Theme.color.hover
        palette.light: Theme.color.hoverFill
        palette.midlight: Theme.color.mediumorange2
    }
}
