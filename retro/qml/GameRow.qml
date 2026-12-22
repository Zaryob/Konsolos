import QtQuick
import Konsolos.Common

// A row of the game list: coral background when selected, faded ones above it.
Rectangle {
    id: row

    property string title: ""
    property bool favorite: false
    property bool selected: false
    property bool dimmed: false

    signal tapped()

    height: 44
    radius: 10
    color: selected ? Theme.retroAccent : "transparent"

    Text {
        id: label
        anchors.left: parent.left
        anchors.leftMargin: 12
        anchors.right: star.left
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        text: row.title
        elide: Text.ElideRight
        color: row.selected ? Theme.retroAccentText : row.dimmed ? Theme.retroQuiet : Theme.retroText
        font {
            family: Theme.sans
            pixelSize: 14
            weight: row.selected ? Font.DemiBold : Font.Normal
        }
    }

    StarIcon {
        id: star
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        visible: row.favorite
        size: 14
        color: row.selected ? Theme.retroAccentText : Theme.retroStar
    }

    MouseArea {
        anchors.fill: parent
        onClicked: row.tapped()
    }
}
