import QtQuick
import Konsolos.Common

// One action row of the pause menu: icon, label, right-side text.
Rectangle {
    id: row

    required property string action
    required property string label
    required property string icon

    property bool current: false
    property bool disabled: false
    property string rightText: ""
    property bool rightAlert: false

    signal activated()

    readonly property bool isExit: action === "exit"
    readonly property color foreground: current ? Theme.retroAccentText
                                        : disabled ? Theme.retroQuiet
                                        : isExit ? Theme.retroExit
                                        : Theme.retroText
    readonly property color iconColor: current ? Theme.retroAccentText
                                     : disabled ? Theme.retroQuiet
                                     : isExit ? Theme.retroExit
                                     : Theme.retroSoft
    readonly property color rightColor: rightAlert ? Theme.retroExit
                                      : current ? Theme.retroAccentText
                                      : Theme.retroQuiet

    height: 44
    radius: 10
    color: current ? Theme.retroAccent : "transparent"

    Row {
        id: rowLabel
        anchors {
            left: parent.left
            leftMargin: 12
            right: rowRight.left
            rightMargin: 10
            verticalCenter: parent.verticalCenter
        }
        spacing: 10

        MenuIcon {
            id: rowIcon
            visible: row.icon !== ""
            name: row.icon
            color: row.iconColor
        }

        Text {
            width: Math.max(0, rowLabel.width - (rowIcon.visible ? rowIcon.width + rowLabel.spacing : 0))
            text: row.label
            color: row.foreground
            elide: Text.ElideRight
            font {
                family: Theme.sans
                pixelSize: 14
                bold: row.current
            }
        }
    }

    Text {
        id: rowRight
        anchors {
            right: parent.right
            rightMargin: 12
            verticalCenter: parent.verticalCenter
        }
        text: row.rightText
        color: row.rightColor
        font {
            family: Theme.sans
            pixelSize: 12
            bold: row.current
        }
    }

    TapHandler {
        onTapped: row.activated()
    }
}
