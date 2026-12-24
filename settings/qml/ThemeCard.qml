import QtQuick
import Konsolos.Common

Item {
    id: card

    required property var modelData
    required property int index
    property bool chosen: false
    property bool highlighted: false

    signal clicked()

    implicitWidth: 148
    implicitHeight: 138

    Accessible.role: Accessible.Button
    Accessible.name: card.modelData ? card.modelData.name : ""
    Accessible.onPressAction: card.clicked()

    Rectangle {
        id: frame
        anchors.fill: parent
        radius: 10
        color: card.modelData.bg
        border.width: 1
        border.color: card.modelData.border

        Rectangle {
            id: bar
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 1
            height: 14
            radius: 9
            color: card.modelData.panel

            Rectangle {
                anchors.left: parent.left
                anchors.leftMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                width: 34
                height: 4
                radius: 2
                color: card.modelData.accent
            }
        }

        Row {
            id: tiles
            anchors.top: bar.bottom
            anchors.topMargin: 6
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 6
            anchors.rightMargin: 6
            spacing: 4

            Rectangle {
                width: (tiles.width - 2 * tiles.spacing) / 3
                height: 30
                radius: 4
                color: card.modelData.panel
                border.width: 1
                border.color: card.modelData.accent

                Rectangle {
                    anchors.centerIn: parent
                    width: 10
                    height: 10
                    radius: 2
                    color: card.modelData.accent
                }
            }

            Rectangle {
                width: (tiles.width - 2 * tiles.spacing) / 3
                height: 30
                radius: 4
                color: card.modelData.panel
                border.width: 1
                border.color: card.modelData.border

                Rectangle {
                    anchors.centerIn: parent
                    width: 10
                    height: 10
                    radius: 2
                    color: card.modelData.muted
                }
            }

            Rectangle {
                width: (tiles.width - 2 * tiles.spacing) / 3
                height: 30
                radius: 4
                color: card.modelData.panel
                border.width: 1
                border.color: card.modelData.border

                Rectangle {
                    anchors.centerIn: parent
                    width: 10
                    height: 10
                    radius: 2
                    color: card.modelData.muted
                }
            }
        }

        Text {
            id: nameText
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: subtitle.top
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            anchors.bottomMargin: 2
            text: card.modelData.name
            color: card.modelData.text
            font.family: Theme.mono
            font.pixelSize: 13
            font.bold: true
            elide: Text.ElideRight
        }

        Text {
            id: subtitle
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            anchors.bottomMargin: 8
            text: card.chosen ? qsTr("kullanımda")
                              : (card.modelData.user ? qsTr("sizin temanız") : "")
            color: card.modelData.muted
            font.family: Theme.mono
            font.pixelSize: 11
            elide: Text.ElideRight
            visible: text.length > 0
        }
    }

    Rectangle {
        id: ring
        anchors.fill: parent
        anchors.margins: -3
        radius: 13
        color: "transparent"
        border.width: 2
        border.color: card.highlighted ? Theme.accent : Theme.muted
        visible: card.highlighted || card.chosen
        antialiasing: true
    }

    MouseArea {
        anchors.fill: parent
        onClicked: card.clicked()
    }
}
