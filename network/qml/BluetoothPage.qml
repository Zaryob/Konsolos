import QtQuick
import Konsolos.Network
import PT35

// Bluetooth: adaptörün güç durumu salt okunur.
FocusScope {
    id: page

    property BluetoothStatus bluetooth
    property bool active: false

    function focusPage() {
        page.forceActiveFocus()
    }

    onActiveChanged: {
        if (page.active && page.bluetooth)
            page.bluetooth.refresh()
    }

    Column {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Rectangle {
            width: parent.width
            height: 64
            radius: 9
            color: Theme.panel
            border.width: 1
            border.color: Theme.border

            Row {
                anchors { fill: parent; margins: 12 }
                spacing: 10

                Item {
                    width: 10
                    height: parent.height

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 8
                        height: 8
                        radius: 4
                        color: page.bluetooth && page.bluetooth.available
                               ? (page.bluetooth.powered ? Theme.ok : Theme.muted)
                               : Theme.muted
                    }
                }

                Item {
                    width: parent.width - 20
                    height: parent.height

                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width
                        spacing: 2

                        Text {
                            text: qsTr("Adaptör")
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 10 }
                        }
                        Text {
                            text: !page.bluetooth
                                  ? qsTr("bilinmiyor")
                                  : (!page.bluetooth.available
                                     ? qsTr("org.bluez yok")
                                     : (page.bluetooth.powered ? qsTr("açık") : qsTr("kapalı")))
                            color: Theme.text
                            font { family: Theme.mono; pixelSize: 13; bold: true }
                        }
                    }
                }
            }
        }

        Text {
            text: qsTr("Eşleştirme sonraki sürümde")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }
}
