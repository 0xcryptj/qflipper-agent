import QtQuick 2.15

import QFlipper 1.0

Item {
    id: overlay

    property Rectangle backgroundRect

    readonly property var deviceState: Backend.deviceState
    readonly property var deviceInfo: deviceState ? deviceState.info : undefined

    // Layouts are drawn for a 396 pixel high area, this centers them in a higher one
    readonly property int offsetY: Math.max(0, Math.round((height - 396) / 2))

    property alias fadeAnimation: fadeAnimation

    visible: opacity > 0
    enabled: visible
    fadeAnimation.duration: 150

    Behavior on opacity {
        PropertyAnimation {
            id: fadeAnimation
            easing.type: Easing.InOutQuad
        }
    }
}
