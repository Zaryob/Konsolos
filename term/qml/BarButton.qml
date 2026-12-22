import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// A button of the key bar: takes no focus and works by touch only.
Rectangle {
    id: root
    property string text: ""
    property bool active: false
    property bool keyboardGlyph: false
    signal clicked()

    implicitWidth: 44
    implicitHeight: 34
    radius: 7
    color: root.active ? Theme.accentTint : Theme.raised
    border.width: 1
    border.color: root.active ? Theme.accent : Theme.border

    Text {
        anchors.centerIn: parent
        visible: !root.keyboardGlyph
        text: root.text
        color: root.active ? Theme.accentText : Theme.text
        font { family: Theme.mono; pixelSize: 12; bold: true }
    }

    // Keyboard icon
    Item {
        anchors.centerIn: parent
        visible: root.keyboardGlyph
        width: 18
        height: 12

        Rectangle {
            anchors.fill: parent
            radius: 2
            color: "transparent"
            border.width: 1
            border.color: Theme.text
        }
        Rectangle { x: 3; y: 3; width: 3; height: 2; color: Theme.text }
        Rectangle { x: 7; y: 3; width: 3; height: 2; color: Theme.text }
        Rectangle { x: 11; y: 3; width: 3; height: 2; color: Theme.text }
        Rectangle { x: 4; y: 7; width: 10; height: 2; color: Theme.text }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.clicked()
    }
}
