import QtQuick
import Konsolos.Common

// A small card: caption, big value, a line under it.
Rectangle {
    id: root
    property string caption: ""
    property string value: ""
    property string detail: ""
    property bool current: false
    property color accent: Theme.accent

    implicitWidth: 180
    implicitHeight: 88
    radius: 8
    color: current ? Theme.panelActive : Theme.panel
    border.width: current ? 2 : 1
    border.color: current ? accent : Theme.border

    Column {
        anchors { fill: parent; margins: 12 }
        spacing: 4
        Text { text: root.caption.toLocaleUpperCase(); color: Theme.muted; font { family: Theme.mono; pixelSize: 10 } }
        Text { text: root.value; color: Theme.text; font { family: Theme.mono; pixelSize: 24; weight: Font.Bold } }
        Text { text: root.detail; color: Theme.textDim; font { family: Theme.mono; pixelSize: 11 } }
    }
}
