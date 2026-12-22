import QtQuick
import Konsolos.Network
import Konsolos.Common

// Small measurement box on the tool pages.
Rectangle {
    id: root

    property string label
    property string value
    property color valueColor: Theme.text

    implicitHeight: 46
    radius: 8
    color: Theme.panel
    border.width: 1
    border.color: Theme.border

    Column {
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
                  leftMargin: 8; rightMargin: 8 }
        spacing: 2

        Text {
            width: parent.width
            text: root.label
            color: Theme.muted
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 10 }
        }
        Text {
            width: parent.width
            text: root.value
            color: root.valueColor
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 15; bold: true }
        }
    }
}
