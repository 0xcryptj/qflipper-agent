import QtQuick 2.15

import Theme 1.0

// Always plain text: what the model says must not be able to load images or show links
Text {
    textFormat: Text.PlainText
    wrapMode: Text.Wrap

    color: Theme.color.lightorange2
    font.pixelSize: 16
    font.letterSpacing: -1
    font.family: "Share Tech Mono"
}
