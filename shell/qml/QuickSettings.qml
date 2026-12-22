import QtQuick
import Konsolos.Common

// The quick settings panel opened with START (slides in from the right).
// Shows some information and the lock, session and power actions.
FocusScope {
    id: root
    property SystemInfo info
    property bool open: false
    signal assistantRequested()
    signal lockRequested()
    signal screenOffRequested()
    signal logoutRequested()
    signal powerOffRequested()
    signal rebootRequested()

    visible: panel.x < width
    Keys.onEscapePressed: open = false

    // Without a battery source the row is not shown at all.
    function infoRows() {
        if (!root.info)
            return []
        const rows = []
        if (root.info.batteryPercent >= 0) {
            rows.push([qsTr("Pil"), root.info.charging
                ? qsTr("%1 (şarjda)").arg(qsTr("%%1").arg(root.info.batteryPercent))
                : qsTr("%%1").arg(root.info.batteryPercent)])
        }
        rows.push([qsTr("Ağ"), root.info.ipAddress
            ? qsTr("%1 %2").arg(root.info.networkName).arg(root.info.ipAddress)
            : qsTr("bağlı değil")])
        rows.push([qsTr("CPU"), root.info.cpuTemp.toFixed(0) + "°C"])
        rows.push([qsTr("RAM"), qsTr("%%1").arg(root.info.ramPercent)])
        rows.push([qsTr("Disk"), qsTr("%1 GB boş").arg(root.info.diskFreeGb.toFixed(1))])
        return rows
    }

    Rectangle {
        anchors.fill: parent
        color: "#000000"
        opacity: root.open ? 0.45 : 0
        Behavior on opacity { NumberAnimation { duration: 150 } }
        MouseArea { anchors.fill: parent; enabled: root.open; onClicked: root.open = false }
    }

    Rectangle {
        id: panel
        width: 260
        height: parent.height
        // Bound to the right edge: an animated x would sweep across the screen when the
        // window gets its size at startup.
        anchors { right: parent.right; rightMargin: root.open ? 0 : -width }
        Behavior on anchors.rightMargin { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        color: Theme.bar
        border.color: Theme.divider

        Column {
            anchors { fill: parent; margins: 16 }
            spacing: 10

            Text {
                text: qsTr("Hızlı ayarlar")
                color: Theme.text
                font { family: Theme.mono; pixelSize: 16; bold: true }
            }

            Repeater {
                model: root.infoRows()
                Row {
                    required property var modelData
                    spacing: 8
                    Text { width: 52; text: modelData[0]; color: Theme.muted; font { family: Theme.mono; pixelSize: 12 } }
                    Text { text: modelData[1]; color: Theme.text; font { family: Theme.mono; pixelSize: 12 } }
                }
            }

            Item { width: 1; height: 6 }

            ListView {
                id: actions
                width: parent.width
                height: 6 * 44
                // interactive only turns off scrolling; keyNavigationEnabled, which the arrow keys
                // need, follows interactive by default.
                interactive: false
                keyNavigationEnabled: true
                focus: true
                spacing: 6
                model: [
                    { label: qsTr("Kâtip'e sor"), icon: "pen", act: function() { root.assistantRequested() } },
                    //: Lock the screen
                    { label: qsTr("Kilitle"), icon: "lock", act: function() { root.lockRequested() } },
                    { label: qsTr("Ekranı kapat"), icon: "eye", act: function() { root.screenOffRequested() } },
                    { label: qsTr("Oturumu kapat"), icon: "logout", act: function() { root.logoutRequested() } },
                    { label: qsTr("Yeniden başlat"), icon: "refresh", act: function() { root.rebootRequested() } },
                    //: Shut the device down (power)
                    { label: qsTr("Kapat"), icon: "power", act: function() { root.powerOffRequested() } }
                ]
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    width: actions.width; height: 38; radius: 10
                    color: ListView.isCurrentItem && root.activeFocus ? Theme.panelActive : Theme.panel
                    border.color: ListView.isCurrentItem && root.activeFocus ? Theme.accent : Theme.border
                    border.width: 1
                    Row {
                        anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                        spacing: 10
                        AppIcon { size: 16; name: modelData.icon; color: Theme.textSoft; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: modelData.label; color: Theme.text; font { family: Theme.mono; pixelSize: 13 } }
                    }
                    MouseArea { anchors.fill: parent; onClicked: modelData.act() }
                }
                Keys.onReturnPressed: model[currentIndex].act()
                Keys.onEnterPressed: model[currentIndex].act()
            }
        }
    }
}
