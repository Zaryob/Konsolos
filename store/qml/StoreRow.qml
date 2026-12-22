import QtQuick
import Konsolos.Common

// One app or package in a list of the store.
Rectangle {
    id: root

    required property int index
    required property string name
    required property string summary
    required property string category
    required property string iconPath
    required property bool installed

    property bool selected: false

    signal clicked()

    readonly property string fallbackIcon: {
        switch (root.category) {
        case "games": return "gamepad"
        case "internet": return "wifi"
        case "media": return "music"
        case "office": return "file"
        case "development": return "terminal"
        case "graphics": return "pen"
        case "system": return "activity"
        case "": return "archive"
        }
        return "grid"
    }

    height: 52
    radius: 9
    color: root.selected ? Theme.appTint("store") : "transparent"
    border.width: root.selected ? 2 : 0
    border.color: Theme.appColor("store")

    Item {
        id: picture
        anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
        width: 36; height: 36

        KIcon {
            anchors.centerIn: parent
            visible: image.status !== Image.Ready
            name: root.fallbackIcon
            color: Theme.appColor("store")
            size: 24
        }
        Image {
            id: image
            anchors.fill: parent
            source: root.iconPath.length > 0 ? "file://" + root.iconPath : ""
            sourceSize: Qt.size(72, 72)
            asynchronous: true
            fillMode: Image.PreserveAspectFit
        }
    }

    Column {
        anchors { left: picture.right; leftMargin: 10; right: badge.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
        spacing: 3

        Text {
            width: parent.width
            text: root.name
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Theme.text
            font { family: Theme.mono; pixelSize: 13; bold: true }
        }
        Text {
            width: parent.width
            text: root.summary
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    Text {
        id: badge
        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
        width: visible ? implicitWidth : 0
        visible: root.installed
        text: qsTr("kurulu")
        color: Theme.ok
        font { family: Theme.mono; pixelSize: 10 }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.clicked()
    }
}
