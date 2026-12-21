import QtQuick
import Konsolos.Common

// Single key cap: round for one character, pill for words.
Rectangle {
    id: root
    property string key
    property bool accent: false
    property color accentColor: Theme.accent
    property color accentTextColor: Theme.bg

    readonly property bool round: key.length === 1
    readonly property bool wide: key.length > 3

    implicitHeight: Theme.keyChipHeight
    implicitWidth: Math.max(implicitHeight, label.implicitWidth + (wide ? 14 : 12))
    radius: round ? height / 2 : (wide ? 9 : 5)
    color: accent ? accentColor : Theme.keycap

    Text {
        id: label
        anchors.centerIn: parent
        text: root.key
        color: root.accent ? root.accentTextColor : Theme.text
        font { family: Theme.mono; pixelSize: root.wide ? 10 : 11; bold: true }
    }
}
