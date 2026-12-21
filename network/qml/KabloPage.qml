import QtQuick
import Konsolos.Network
import Konsolos.Common

// Kablo: yalnızca ethernet aygıtları.
FocusScope {
    id: page

    property NetworkState net
    property bool active: false

    readonly property var items: page.ethernetDevices()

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

    Column {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 6

        Repeater {
            model: page.items

            delegate: Rectangle {
                required property var modelData

                width: parent.width
                height: 48
                radius: 9
                color: Theme.panel
                border.width: 1
                border.color: Theme.border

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
            visible: page.items.length === 0
            text: qsTr("kablo arayüzü yok")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }
}
