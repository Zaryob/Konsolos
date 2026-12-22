import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// An option in the panel. "detail" shows the grid size of the selected font size.
Rectangle {
    id: root
    property string text: ""
    property string detail: ""
    property bool chosen: false
    property bool highlighted: false
    property bool dimmed: false
    signal clicked()

    implicitWidth: content.implicitWidth + 20
    implicitHeight: 32
    radius: 7
    color: root.chosen ? Theme.accentTint : Theme.raised
    border.width: root.highlighted ? 2 : 1
    border.color: (root.highlighted || root.chosen) ? Theme.accent : Theme.border
    opacity: root.dimmed ? 0.45 : 1.0

    Row {
        id: content
        anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
        spacing: 6

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.chosen ? Theme.accentText : Theme.textSoft
            font { family: Theme.mono; pixelSize: 12; bold: root.chosen }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.detail.length > 0
            text: root.detail
            color: Theme.warnText
            font { family: Theme.mono; pixelSize: 11; weight: Font.Normal }
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: !root.dimmed
        onClicked: root.clicked()
    }
}
