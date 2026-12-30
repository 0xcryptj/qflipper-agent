import QtQuick 2.15

import Theme 1.0

// Draws the text art from Art.qml as large as fits, one character per cell
Item {
    id: control

    readonly property int rows: Art.rows.length
    readonly property int columns: Art.rows[0].length

    readonly property real cellHeight: Math.min(height / rows, width / (columns * Art.ratio))
    readonly property real cellWidth: cellHeight * Art.ratio

    Canvas {
        width: Math.ceil(control.cellWidth * control.columns)
        height: Math.ceil(control.cellHeight * control.rows)
        anchors.centerIn: parent

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            const ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            ctx.font = "%1px \"Share Tech Mono\"".arg(Math.max(4, Math.round(control.cellHeight * 0.95)));

            for(let row = 0; row < control.rows; ++row) {
                for(let column = 0; column < control.columns; ++column) {
                    const character = Art.rows[row][column];

                    if(character !== " ") {
                        const brightness = Art.levels[row][column] / 9;
                        ctx.fillStyle = Qt.rgba(0.35 + 0.65 * brightness, 0.02 + 0.2 * brightness, 0.03 + 0.2 * brightness, 1);
                        ctx.fillText(character, column * control.cellWidth, (row + 0.82) * control.cellHeight);
                    }
                }
            }
        }
    }
}
