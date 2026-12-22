import QtQuick
import Konsolos.Common

// Bottom hint line: SELECT + START opens the menu, B resumes.
Item {
    id: hints

    implicitHeight: 16

    Row {
        id: openHint
        anchors {
            left: parent.left
            bottom: parent.bottom
        }
        spacing: 4

        Rectangle {
            width: selectLabel.implicitWidth + 10
            height: 16
            radius: 8
            color: Theme.retroChip
            Text {
                id: selectLabel
                anchors.centerIn: parent
                text: "SELECT"
                color: Theme.retroText
                font {
                    family: Theme.sans
                    pixelSize: 9
                    bold: true
                }
            }
        }
        Text {
            text: "+"
            color: Theme.retroQuiet
            font {
                family: Theme.sans
                pixelSize: 11
            }
        }
        Rectangle {
            width: startLabel.implicitWidth + 10
            height: 16
            radius: 8
            color: Theme.retroChip
            Text {
                id: startLabel
                anchors.centerIn: parent
                text: "START"
                color: Theme.retroText
                font {
                    family: Theme.sans
                    pixelSize: 9
                    bold: true
                }
            }
        }
        Text {
            //: The SELECT + START key pair opens the menu
            text: qsTr("açar")
            color: Theme.retroQuiet
            font {
                family: Theme.sans
                pixelSize: 11
            }
        }
    }

    Row {
        id: backHint
        anchors {
            right: parent.right
            bottom: parent.bottom
        }
        spacing: 4

        Rectangle {
            width: 16
            height: 16
            radius: 8
            color: Theme.retroChip
            Text {
                anchors.centerIn: parent
                text: "B"
                color: Theme.retroText
                font {
                    family: Theme.sans
                    pixelSize: 10
                    bold: true
                }
            }
        }
        Text {
            //: The B key returns from the menu to the game
            text: qsTr("devam")
            color: Theme.retroQuiet
            font {
                family: Theme.sans
                pixelSize: 11
            }
        }
    }
}
