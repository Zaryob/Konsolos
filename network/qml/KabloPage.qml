import QtQuick
import Konsolos.Network
import Konsolos.Common

// Wired: Ethernet devices only. A opens the settings of the selected one.
FocusScope {
    id: page

    property NetworkState net
    property bool active: false

    property int currentIndex: 0

    signal settingsRequested(string iface)

    readonly property var items: page.ethernetDevices()
    readonly property string selectedInterface: {
        const device = page.items[Math.min(page.currentIndex, page.items.length - 1)]
        return device && device.iface !== undefined ? String(device.iface) : ""
    }

    function ethernetDevices() {
        var out = []
        var devices = page.net ? page.net.devices : []
        for (var i = 0; i < devices.length; ++i) {
            var device = devices[i]
            if (!device)
                continue
            var type = device.type ? String(device.type).toLowerCase() : ""
            if (type.indexOf("eth") !== 0 && type !== "wired")
                continue
            out.push(device)
        }
        return out
    }

    function focusPage() {
        page.forceActiveFocus()
    }

    onActiveChanged: if (page.active) page.forceActiveFocus()

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Up)
            page.currentIndex = Math.max(0, page.currentIndex - 1)
        else if (event.key === Qt.Key_Down)
            page.currentIndex = Math.max(0, Math.min(page.items.length - 1, page.currentIndex + 1))
        else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && page.selectedInterface.length > 0)
            page.settingsRequested(page.selectedInterface)
        else
            return
        event.accepted = true
    }

    Column {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 6

        Repeater {
            model: page.items

            delegate: Rectangle {
                id: deviceRow
                required property int index
                required property var modelData
                readonly property bool selected: deviceRow.index === page.currentIndex

                width: parent.width
                height: 48
                radius: 9
                color: deviceRow.selected ? Theme.appTint("network") : Theme.panel
                border.width: deviceRow.selected ? 2 : 1
                border.color: deviceRow.selected ? Theme.appColor("network") : Theme.border

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        page.currentIndex = deviceRow.index
                        page.settingsRequested(page.selectedInterface)
                    }
                }

                Row {
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
                              leftMargin: 10; rightMargin: 10 }
                    spacing: 10

                    Item {
                        width: parent.width - 150
                        height: 30

                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width
                            spacing: 2

                            Text {
                                width: parent.width
                                text: modelData && modelData.iface !== undefined ? String(modelData.iface) : ""
                                color: Theme.text
                                elide: Text.ElideRight
                                font { family: Theme.mono; pixelSize: 13; bold: true }
                            }
                            Text {
                                width: parent.width
                                text: modelData && modelData.state !== undefined ? String(modelData.state) : ""
                                color: Theme.muted
                                elide: Text.ElideRight
                                font { family: Theme.mono; pixelSize: 10 }
                            }
                        }
                    }

                    Item {
                        width: 130
                        height: 30

                        Text {
                            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                            text: modelData && modelData.active === true && modelData.ip4 !== undefined
                                  ? String(modelData.ip4) : "—"
                            color: modelData && modelData.active === true ? Theme.text : Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                    }
                }
            }
        }

        Text {
            visible: page.items.length > 0
            width: parent.width
            wrapMode: Text.Wrap
            topPadding: 4
            text: qsTr("A: adres ayarları ve VLAN")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }

        Text {
            visible: page.items.length === 0
            text: qsTr("kablo arayüzü yok")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }
}
