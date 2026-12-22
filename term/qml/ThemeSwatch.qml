import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// Theme sample: looks like a small terminal window.
Rectangle {
    id: root
    property var theme: ({})
    property bool chosen: false
    property bool highlighted: false
    signal clicked()

    width: 62    // five of them fit side by side in the panel
    height: 58
    radius: 8
    color: root.theme && root.theme.bg ? root.theme.bg : Theme.bg
    border.width: 2
    border.color: root.chosen ? Theme.accent : Theme.border

    // Focus ring when not selected: 2 px accent outside the edge.
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: 10
        color: "transparent"
        border.width: 2
        border.color: Theme.accent
        visible: root.highlighted && !root.chosen
    }

    Column {
        anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 6; rightMargin: 6; topMargin: 6 }
        spacing: 3

        Row {
            spacing: 3
            Text {
                text: "$ ls"
                color: root.theme && root.theme.fg ? root.theme.fg : Theme.text
                font { family: Theme.mono; pixelSize: 10 }
            }
            Text {
                text: "~/"
                color: root.theme && root.theme.accent ? root.theme.accent : Theme.accent
                font { family: Theme.mono; pixelSize: 10 }
            }
        }
        Text {
            width: parent.width
            text: root.theme && root.theme.name ? root.theme.name : ""
            elide: Text.ElideRight
            color: root.theme && root.theme.fg ? root.theme.fg : Theme.text
            font { family: Theme.mono; pixelSize: 10; bold: true }
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.clicked()
    }
}
