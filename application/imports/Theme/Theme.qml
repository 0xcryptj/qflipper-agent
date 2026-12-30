pragma Singleton

import QtQuick 2.15

QtObject {
    readonly property var color: QtObject {
        readonly property color transparent: Qt.rgba(0, 0, 0, 0)

        // Names are qFlipper's, so that its updates still merge. Here "orange" is the main red,
        // and "red" is the amber used for warnings, errors and destructive actions.
        readonly property color lightorange1: "#ff5c54"
        readonly property color lightorange2: "#ff2e2e"
        readonly property color lightorange3: "#d9282d"
        readonly property color darkorange1: "#3d0508"
        readonly property color darkorange2: "#2a0a0c"
        readonly property color mediumorange1: "#a3222a"
        readonly property color mediumorange2: "#7a1216"
        readonly property color mediumorange3: "#5c0a0e"
        readonly property color mediumorange4: "#b0252b"
        readonly property color mediumorange5: "#a81f25"

        readonly property color pale: "#ff9a94"

        // The Flipper's own screen stays orange
        readonly property color screen: "#fe8a2c"
        readonly property color screenInk: "#491d00"

        // Whatever the mouse is over
        readonly property color hover: "#fe8a2c"
        readonly property color hoverFill: "#4a2204"

        readonly property color lightgreen: "#2ed832"
        readonly property color mediumgreen1: "#285b12"
        readonly property color mediumgreen2: "#203812"
        readonly property color darkgreen: "#0c160c"

        readonly property color lightblue: "#228cff"
        readonly property color mediumblue: "#143c66"
        readonly property color darkblue1: "#11355c"
        readonly property color darkblue2: "#152b47"

        readonly property color lightred1: "#ffb000"
        readonly property color lightred2: "#ffa51f"
        readonly property color lightred3: "#ff9d00"
        readonly property color lightred4: "#ffb000"
        readonly property color mediumred1: "#8a5f10"
        readonly property color mediumred2: "#5c3f0a"
        readonly property color darkred1: "#3a2703"
        readonly property color darkred2: "#2e1f00"
    }

    readonly property var timing: QtObject {
        readonly property int toolTipDelay: 500
    }
}
