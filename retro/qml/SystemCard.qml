import QtQuick
import Konsolos.Common

// System card: the big one in the middle and its neighbours. A system with games is
// coloured, one without games is grey.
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

    readonly property bool hasGames: gameCount > 0
    readonly property bool bright: center && hasGames
    readonly property color mainColor: bright ? Theme.retroAccentText : hasGames ? Theme.retroText : Theme.retroQuiet
    readonly property color sideColor: bright ? Theme.retroAccentText : hasGames ? Theme.retroAccentSoft : Theme.retroQuiet

    radius: center ? 22 : 18
    color: bright ? Theme.retroAccent
         : hasGames ? Qt.tint(Theme.retroPanel, Qt.alpha(Theme.retroAccent, 0.22)) : Theme.retroPanel
    border.width: center && !hasGames ? 3 : 0
    border.color: Theme.retroQuiet
    opacity: ghost ? 0.5 : (hasGames || center ? 1.0 : 0.6)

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
            color: card.bright ? Theme.retroAccentText : card.hasGames ? Theme.retroAccent : Theme.retroQuiet
            fill: card.bright ? Theme.retroAccentLight
                : card.hasGames ? Qt.alpha(Theme.retroAccent, 0.25) : "transparent"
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
                color: card.mainColor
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
                    text: card.hasGames ? qsTr("%n oyun", "", card.gameCount) : qsTr("oyun yok")
                    color: card.sideColor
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
                    color: card.sideColor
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
