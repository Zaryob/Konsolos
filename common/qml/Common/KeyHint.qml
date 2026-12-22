import QtQuick
import Konsolos.Common

// One hint in the bottom bar: key cap and description.
Row {
    id: root
    property string key
    property string label
    property bool round: key.length === 1
    property string fontFamily: Theme.mono
    property color capColor: Theme.keycap
    property color capTextColor: Theme.textSoft
    property color labelColor: Theme.textSoft
    property bool accent: false
    property color accentColor: Theme.accent
    property color accentTextColor: Theme.bg

    spacing: 6
    height: 18

    // Tapping a hint is the same as pressing the key.
    TapHandler {
        enabled: KeyTap.canSend(root.key)
        margin: 9
        onTapped: KeyTap.send(root.key)
    }

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        height: 18
        width: root.round ? 18 : Math.max(18, keyText.implicitWidth + 12)
        radius: root.round ? 9 : (root.key.length > 3 ? 9 : 5)
        color: root.accent ? root.accentColor : root.capColor
        Text {
            id: keyText
            anchors.centerIn: parent
            text: root.key
            color: root.accent ? root.accentTextColor : root.capTextColor
            font { family: root.fontFamily; pixelSize: root.key.length > 3 ? 10 : 11; bold: true }
        }
    }
    Text {
        anchors.verticalCenter: parent.verticalCenter
        text: root.label
        color: root.labelColor
        font { family: root.fontFamily; pixelSize: 12 }
    }
}
