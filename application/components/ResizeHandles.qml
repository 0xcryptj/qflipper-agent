import QtQuick 2.15
import QtQuick.Window 2.15

// The window has no system frame, so its edges have to be made draggable
Item {
    id: control

    Repeater {
        model: [
            { edges: Qt.LeftEdge, cursor: Qt.SizeHorCursor },
            { edges: Qt.RightEdge, cursor: Qt.SizeHorCursor },
            { edges: Qt.TopEdge, cursor: Qt.SizeVerCursor },
            { edges: Qt.BottomEdge, cursor: Qt.SizeVerCursor },
            { edges: Qt.TopEdge | Qt.LeftEdge, cursor: Qt.SizeFDiagCursor },
            { edges: Qt.BottomEdge | Qt.RightEdge, cursor: Qt.SizeFDiagCursor },
            { edges: Qt.TopEdge | Qt.RightEdge, cursor: Qt.SizeBDiagCursor },
            { edges: Qt.BottomEdge | Qt.LeftEdge, cursor: Qt.SizeBDiagCursor }
        ]

        MouseArea {
            readonly property int edges: modelData.edges
            readonly property bool isCorner: index > 3
            readonly property int thickness: isCorner ? 14 : 6

            width: edges & (Qt.LeftEdge | Qt.RightEdge) ? thickness : control.width
            height: edges & (Qt.TopEdge | Qt.BottomEdge) ? thickness : control.height
            x: edges & Qt.RightEdge ? control.width - width : 0
            y: edges & Qt.BottomEdge ? control.height - height : 0

            cursorShape: modelData.cursor

            // macOS cannot do it for us
            property bool isManual: false
            property point start
            property rect startGeometry

            onPressed: function(mouse) {
                const win = control.Window.window;
                isManual = !win.startSystemResize(edges);
                start = mapToGlobal(mouse.x, mouse.y);
                startGeometry = Qt.rect(win.x, win.y, win.width, win.height);
            }

            onPositionChanged: function(mouse) {
                if(!isManual || !pressed) return;

                const win = control.Window.window;
                const now = mapToGlobal(mouse.x, mouse.y);
                const width = startGeometry.width + (now.x - start.x) * (edges & Qt.LeftEdge ? -1 : edges & Qt.RightEdge ? 1 : 0);
                const height = startGeometry.height + (now.y - start.y) * (edges & Qt.TopEdge ? -1 : edges & Qt.BottomEdge ? 1 : 0);

                win.width = Math.max(win.minimumWidth, width);
                win.height = Math.max(win.minimumHeight, height);
                if(edges & Qt.LeftEdge) win.x = startGeometry.x + startGeometry.width - win.width;
                if(edges & Qt.TopEdge) win.y = startGeometry.y + startGeometry.height - win.height;
            }
        }
    }
}
