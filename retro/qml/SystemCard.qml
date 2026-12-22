import QtQuick
import Konsolos.Common

// System card: the big one in the middle and its neighbours.
Rectangle {
    id: card

    property var system: ({})
    property bool center: false
    property bool ghost: false

    signal clicked()

    readonly property string systemId: system && system.id !== undefined ? system.id : ""
    readonly property string systemName: system && system.name !== undefined ? system.name : ""
    readonly property int gameCount: system && system.gameCount !== undefined ? system.gameCount : 0
    readonly property string scaleText: system && system.scaleText !== undefined ? system.scaleText : ""

    radius: center ? 22 : 18
    color: center ? Theme.retroAccent : Theme.retroPanel
    opacity: ghost ? 0.5 : 1.0

    MouseArea {
        anchors.fill: parent
        onClicked: card.clicked()
    }

    Item {
        id: content
        anchors.fill: parent
        anchors.margins: card.center ? 20 : 16
        visible: !card.ghost

        SystemIcon {
            id: icon
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            width: card.center ? 150 : 80
            height: card.center ? 90 : 60
            name: card.systemId
            color: card.center ? Theme.retroAccentText : Theme.retroQuiet
            fill: card.center ? Theme.retroAccentLight : "transparent"
        }

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            spacing: card.center ? 6 : 4

            Text {
                width: parent.width
                text: card.systemName
                elide: Text.ElideRight
                maximumLineCount: 2
                wrapMode: Text.WordWrap
                lineHeight: 1.1
                lineHeightMode: Text.ProportionalHeight
                color: card.center ? Theme.retroAccentText : Theme.retroText
                font {
                    family: Theme.display
                    pixelSize: card.center ? 26 : 17
                    bold: true
                }
            }

            Item {
                width: parent.width
                height: card.center ? 17 : 15

                Text {
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("%n oyun", "", card.gameCount)
                    color: card.center ? Theme.retroAccentText : Theme.retroQuiet
                    font {
                        family: Theme.sans
                        pixelSize: card.center ? 13 : 12
                        weight: card.center ? Font.DemiBold : Font.Normal
                    }
                }

                Text {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: card.center && card.scaleText.length > 0
                    text: card.scaleText
                    color: Theme.retroAccentText
                    font {
                        family: Theme.sans
                        pixelSize: 13
                        weight: Font.DemiBold
                    }
                }
            }
        }
    }
}
