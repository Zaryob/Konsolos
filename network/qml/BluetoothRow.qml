import QtQuick
import Konsolos.Network
import Konsolos.Common

// One Bluetooth device in the list: icon, name, badge, and battery or signal on the right.
Rectangle {
    id: root

    property var device: ({})
    property bool selected: false
    property bool busy: false
    // This device plays the sound now.
    property bool soundHere: false

    signal clicked()

    readonly property bool connected: root.device.connected === true
    readonly property bool paired: root.device.paired === true
    readonly property bool nameless: root.device.name === root.device.address
                                     || String(root.device.name).replace(/-/g, ":") === root.device.address
    readonly property int battery: root.device.battery !== undefined ? root.device.battery : -1
    readonly property int bars: {
        const rssi = root.device.rssi || 0
        return rssi === 0 ? 0 : rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -78 ? 2 : 1
    }
    readonly property color appColor: Theme.appColor("network")

    function kindText(icon) {
        return icon === "audio" ? qsTr("Kulaklık") : icon === "speaker" ? qsTr("Hoparlör")
             : icon === "keyboard" ? qsTr("Klavye") : icon === "mouse" ? qsTr("Fare")
             : icon === "phone" ? qsTr("Telefon") : icon === "computer" ? qsTr("Bilgisayar")
             : icon === "gamepad" ? qsTr("Oyun kolu") : qsTr("Cihaz")
    }

    height: 42
    radius: 8
    color: root.selected ? Theme.appTint("network") : "transparent"
    border { width: 2; color: root.selected ? root.appColor : "transparent" }

    MouseArea { anchors.fill: parent; onClicked: root.clicked() }

    KIcon {
        id: icon
        anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
        name: root.device.icon === "other" || !root.device.icon ? (root.nameless ? "help" : "bluetooth") : root.device.icon
        color: root.connected ? root.appColor : root.nameless && !root.paired ? Theme.muted : Theme.textSoft
        size: 16
    }

    Column {
        anchors { left: icon.right; leftMargin: 10; right: side.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
        spacing: 1

        Row {
            width: parent.width
            spacing: 6

            Text {
                width: Math.min(implicitWidth, parent.width - (badge.visible ? badge.width + 6 : 0))
                text: root.device.name || ""
                color: root.nameless && !root.paired ? Theme.muted : Theme.text
                elide: Text.ElideRight
                font { family: Theme.mono; pixelSize: 13; bold: true }
            }
            Rectangle {
                id: badge
                anchors.verticalCenter: parent.verticalCenter
                visible: root.paired || !root.nameless
                width: badgeText.implicitWidth + 10
                height: 15
                radius: 4
                color: root.connected ? Theme.chipBg : Theme.panel
                Text {
                    id: badgeText
                    anchors.centerIn: parent
                    text: root.connected ? qsTr("bağlı") : root.paired ? qsTr("kapalı") : qsTr("yeni")
                    color: root.connected ? Theme.ok : root.paired ? Theme.muted : root.appColor
                    font { family: Theme.mono; pixelSize: 10 }
                }
            }
        }
        Text {
            width: parent.width
            text: root.busy ? qsTr("bağlanıyor…")
                : root.nameless && !root.paired ? qsTr("Adı yok")
                : root.kindText(root.device.icon) + (root.soundHere && root.connected ? qsTr(" · ses çıkışı") : "")
            color: root.busy ? root.appColor : Theme.muted
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 10 }
        }
    }

    Item {
        id: side
        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
        width: root.battery >= 0 && root.connected ? batteryRow.width : 18
        height: 16

        Row {
            id: batteryRow
            visible: root.battery >= 0 && root.connected
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            KIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: "battery"
                size: 16
                color: root.battery <= 5 ? Theme.danger : root.battery <= 15 ? Theme.accent : Theme.ok
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("%%1").arg(root.battery)
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 11 }
            }
        }
        SignalBars {
            visible: !root.connected && root.bars > 0
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            bars: root.bars
        }
    }
}
