import QtQuick
import Konsolos.Common

// The top status bar: title on the left, clock in the middle, network and battery on the right.
Rectangle {
    id: root
    property string title: "konsolos"
    property color titleColor: Theme.accent
    property SystemInfo info

    height: Theme.statusBarHeight
    color: Theme.bg

    function batteryText() {
        if (!info || info.batteryPercent < 0)
            return ""
        return (info.charging ? "⚡" : "") + qsTr("%%1").arg(info.batteryPercent)
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: Theme.divider
    }

    Text {
        anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
        text: root.title
        color: root.titleColor
        font { family: Theme.mono; pixelSize: 12; bold: true }
    }

    Text {
        id: clock
        anchors.centerIn: parent
        color: Theme.textSoft
        font { family: Theme.mono; pixelSize: 12 }
        text: Qt.formatTime(new Date(), "HH:mm")
        Timer {
            interval: 5000; running: true; repeat: true
            onTriggered: clock.text = Qt.formatTime(new Date(), "HH:mm")
        }
    }

    Row {
        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
        spacing: 10

        Text {
            visible: root.info && root.info.networkName.length > 0
            text: root.info ? root.info.networkName : ""
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 12 }
        }

        // Battery icon: outer frame and filled part
        Item {
            width: 22; height: 12
            anchors.verticalCenter: parent.verticalCenter
            visible: root.info && root.info.batteryPercent >= 0
            Rectangle {
                width: 20; height: 12; radius: 2
                color: "transparent"; border.color: Theme.textSoft; border.width: 1.5
                Rectangle {
                    x: 2; y: 2; height: 8
                    width: root.info ? Math.max(1, 16 * root.info.batteryPercent / 100) : 0
                    color: root.info && root.info.batteryPercent <= 15 ? Theme.danger : Theme.textSoft
                }
            }
            Rectangle { x: 20; y: 4; width: 2; height: 4; color: Theme.textSoft }
        }
        Text {
            visible: root.info && root.info.batteryPercent >= 0
            text: root.batteryText()
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 12 }
        }
    }
}
