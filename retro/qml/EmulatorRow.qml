import QtQuick
import Konsolos.Common

// One line of the emulator list: console icon, names, a short note and the state.
Rectangle {
    id: row

    property string icon: ""
    property string title: ""
    property string note: ""
    property string stateText: ""
    property bool installed: false
    property bool working: false
    property bool selected: false

    signal tapped()

    height: 50
    radius: 10
    color: selected ? Theme.retroChip : Theme.retroPanel

    Accessible.role: Accessible.ListItem
    Accessible.name: title + ", " + stateText

    Rectangle {
        visible: row.selected
        width: 4
        height: 26
        radius: 2
        color: Theme.retroAccent
        anchors.left: parent.left
        anchors.leftMargin: 4
        anchors.verticalCenter: parent.verticalCenter
    }

    SystemIcon {
        id: iconItem
        anchors.left: parent.left
        anchors.leftMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        width: 48
        height: 32
        name: row.icon
        color: row.selected ? Theme.retroText : Theme.retroSoft
    }

    Column {
        anchors.left: iconItem.right
        anchors.leftMargin: 14
        anchors.right: badge.left
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Text {
            width: parent.width
            text: row.title
            elide: Text.ElideRight
            color: Theme.retroText
            font { family: Theme.sans; pixelSize: 14; weight: Font.DemiBold }
        }

        Text {
            width: parent.width
            text: row.note
            elide: Text.ElideRight
            color: Theme.retroQuiet
            font { family: Theme.sans; pixelSize: 12 }
        }
    }

    Rectangle {
        id: badge
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: badgeText.implicitWidth + 20
        implicitHeight: badgeText.implicitHeight + 8
        radius: height / 2
        color: row.working ? Theme.retroStar
             : row.installed ? Theme.retroTeal
             : row.selected ? Theme.retroAccent : Theme.retroChip

        Text {
            id: badgeText
            anchors.centerIn: parent
            text: row.stateText
            color: (row.working || row.installed || row.selected) ? Theme.retroAccentText : Theme.retroSoft
            font { family: Theme.sans; pixelSize: 12; weight: Font.DemiBold }
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: row.tapped()
    }
}
