import QtQuick
import Konsolos.System
import Konsolos.Common

// Overview card: title, badge, large value and free content.
Rectangle {
    id: root

    property string title: ""
    property string badge: ""
    property string value: ""
    property string unit: ""
    property color valueColor: Theme.text
    property color unitColor: Theme.muted
    property bool focused: false

    default property alias content: body.data

    readonly property color appColor: Theme.appColor("system")

    radius: 10
    color: Theme.panel
    border.width: root.focused ? 2 : 1
    border.color: root.focused ? root.appColor : Theme.border

    Column {
        id: layout
        anchors { fill: parent; leftMargin: 11; rightMargin: 11; topMargin: 9; bottomMargin: 9 }
        spacing: 6

        Row {
            width: parent.width
            spacing: 6

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: root.title
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.badge.length > 0
                width: badgeText.implicitWidth + 12
                height: 16
                radius: 5
                color: Theme.warnTint

                Text {
                    id: badgeText
                    anchors.centerIn: parent
                    text: root.badge
                    color: Theme.warnText
                    font { family: Theme.mono; pixelSize: 10 }
                }
            }
        }

        Item {
            width: parent.width
            height: root.value.length > 0 ? 30 : 0
            visible: root.value.length > 0

            Text {
                id: bigValue
                anchors { left: parent.left; bottom: parent.bottom }
                text: root.value
                color: root.valueColor
                font { family: Theme.mono; pixelSize: 24; bold: true }
            }

            Text {
                anchors { left: bigValue.right; leftMargin: 6; baseline: bigValue.baseline }
                visible: root.unit.length > 0
                text: root.unit
                color: root.unitColor
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        Column {
            id: body
            width: parent.width
            spacing: 4
        }
    }
}
