import QtQuick
import Konsolos.Common

// Status bar: breadcrumb on the left, clock in the middle, battery on the right.
Rectangle {
    id: root

    property string app
    property string kind: "terminal"
    property SystemInfo info
    // Bluetooth: "" off, "on", "connecting", "sound" (headset or speaker connected), "lost".
    property string bluetoothState: ""
    property int bluetoothBattery: -1
    // The clock must not request frames while the screen is off.
    property bool clockEnabled: true

    readonly property color appColor: Theme.appColor(root.kind)

    signal homeRequested()
    signal switcherRequested()

    implicitHeight: Theme.statusBarHeight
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

    Row {
        id: breadcrumb
        anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
        spacing: 6

        Text {
            id: homeText
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("konsolos")
            color: Theme.accent
            font { family: Theme.mono; pixelSize: 12; bold: true }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.app.length > 0
            text: "›"
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 12 }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.app.length > 0
            text: root.app
            color: root.appColor
            font { family: Theme.mono; pixelSize: 12; bold: true }
        }
    }

    Text {
        id: clock
        anchors.centerIn: parent
        color: Theme.textSoft
        font { family: Theme.mono; pixelSize: 12 }
        text: Qt.formatTime(new Date(), "HH:mm")
        Timer {
            interval: 5000; running: root.clockEnabled; repeat: true
            onTriggered: clock.text = Qt.formatTime(new Date(), "HH:mm")
        }
    }

    Row {
        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
        spacing: 10

        Row {
            id: bluetooth
            visible: root.bluetoothState !== ""
            anchors.verticalCenter: parent.verticalCenter
            spacing: 3
            readonly property color tone: root.bluetoothState === "lost" ? Theme.danger
                : root.bluetoothState !== "sound" ? (root.bluetoothState === "on" ? Theme.muted : Theme.sky)
                : root.bluetoothBattery < 0 ? Theme.sky
                : root.bluetoothBattery <= 5 ? Theme.danger : root.bluetoothBattery <= 15 ? Theme.accent : Theme.sky

            KIcon {
                anchors.verticalCenter: parent.verticalCenter
                size: 13
                name: root.bluetoothState === "sound" ? "audio" : root.bluetoothState === "lost" ? "audio-off" : "bluetooth"
                color: bluetooth.tone
                SequentialAnimation on opacity {
                    running: root.bluetoothState === "connecting" && root.clockEnabled
                    loops: Animation.Infinite
                    alwaysRunToEnd: true
                    NumberAnimation { to: 0.3; duration: 450 }
                    NumberAnimation { to: 1; duration: 450 }
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.bluetoothState === "sound" && root.bluetoothBattery >= 0
                text: qsTr("%%1").arg(root.bluetoothBattery)
                color: bluetooth.tone
                font { family: Theme.mono; pixelSize: 12 }
            }
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.info && root.info.networkName.length > 0
            text: root.info ? root.info.networkName : ""
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 12 }
        }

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
            anchors.verticalCenter: parent.verticalCenter
            visible: root.info && root.info.batteryPercent >= 0
            text: root.batteryText()
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 12 }
        }
    }

    MouseArea {
        id: barArea
        anchors.fill: parent
        property real pressY: 0
        property real pressX: 0
        property bool dragged: false

        onPressed: (mouse) => {
            pressY = mouse.y
            pressX = mouse.x
            dragged = false
        }
        onPositionChanged: (mouse) => {
            var dy = mouse.y - pressY
            var dx = mouse.x - pressX
            if (!dragged && dy > 16 && Math.abs(dy) > Math.abs(dx)) {
                dragged = true
                root.switcherRequested()
            }
        }
        onReleased: (mouse) => {
            if (dragged)
                return
            var p = homeText.mapToItem(root, 0, 0)
            if (mouse.x >= p.x - 4 && mouse.x <= p.x + homeText.width + 4)
                root.homeRequested()
        }
    }
}
