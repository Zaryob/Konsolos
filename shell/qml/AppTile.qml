import QtQuick
import Konsolos.Common

// An app tile on the home screen (.tile in the design).
Rectangle {
    id: root
    property int number: 1
    property string title
    property string subtitle
    property string icon
    property string iconPath          // picture of an installed app, instead of icon
    property color iconColor: Theme.accent
    property bool current: false
    property bool alert: false
    signal activated()
    signal held()

    radius: Theme.radius
    color: current ? Theme.panelActive : Theme.panel
    border.width: 2
    border.color: current ? Theme.accent : Theme.border

    Text {
        anchors { top: parent.top; right: parent.right; topMargin: 10; rightMargin: 12 }
        text: root.number
        color: root.current ? Theme.accent : Theme.muted
        font { family: Theme.mono; pixelSize: 12 }
    }

    AppIcon {
        anchors { left: parent.left; top: parent.top; margins: 14 }
        visible: root.iconPath.length === 0
        name: root.icon
        color: root.iconColor
    }

    Image {
        anchors { left: parent.left; top: parent.top; margins: 14 }
        visible: root.iconPath.length > 0
        width: 28; height: 28
        sourceSize: Qt.size(56, 56)
        source: root.iconPath.length > 0 ? "file://" + root.iconPath : ""
    }

    Column {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 14 }
        spacing: 4
        Text {
            width: parent.width; elide: Text.ElideRight
            text: root.title
            color: Theme.text
            font { family: Theme.mono; pixelSize: 17; bold: true }
            // "Retro console" just misses at full size.
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 14
        }
        Text {
            width: parent.width; elide: Text.ElideRight
            text: root.subtitle
            color: root.alert ? Theme.danger : (root.current ? Theme.accentSoft : Theme.muted)
            font { family: Theme.mono; pixelSize: 12 }
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.activated()
        onPressAndHold: root.held()
    }
}
