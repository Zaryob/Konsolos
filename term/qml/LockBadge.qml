import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// Indicator for sticky Ctrl/Alt.
Rectangle {
    id: root
    property string text: ""

    implicitWidth: label.implicitWidth + 16
    implicitHeight: label.implicitHeight + 8
    radius: 6
    color: "#3A2E12"
    border.width: 1
    border.color: Theme.accent

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: "#FFD58A"
        font { family: Theme.mono; pixelSize: 11 }
    }
}
