import QtQuick
import Konsolos.Common
import Konsolos.Pins

// I2C address grid (scan on request) and the PWM state.
FocusScope {
    id: root

    required property I2cScanner scanner

    function handleKey(event) {
        if (event.key === Qt.Key_Y || event.key === Qt.Key_A) {
            root.scanner.scan()
            event.accepted = true
            return true
        }
        return false
    }

    Keys.onPressed: (event) => root.handleKey(event)

    Rectangle {
        id: busPanel
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: 8 }
        width: parent.width * 0.58
        radius: 8
        color: Theme.panel
        border.color: Theme.border

        Text {
            id: title
            anchors { left: parent.left; top: parent.top; margins: 12 }
            text: qsTr("I2C-%1").arg(root.scanner.bus)
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
        Text {
            anchors { right: parent.right; top: parent.top; margins: 12 }
            text: root.scanner.scanning ? qsTr("taranıyor…") : qsTr("Y  Tara")
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 11; weight: Font.Bold }
        }

        Column {
            id: grid
            anchors { left: parent.left; top: title.bottom; leftMargin: 12; topMargin: 10 }
            spacing: 2
            Row {
                spacing: 2
                Item { width: 22; height: 14 }
                Repeater {
                    model: 16
                    Text { required property int index; width: 19; horizontalAlignment: Text.AlignHCenter
                           text: index.toString(16); color: Theme.muted; font { family: Theme.mono; pixelSize: 9 } }
                }
            }
            Repeater {
                model: 8
                delegate: Row {
                    required property int index
                    readonly property int row: index
                    spacing: 2
                    Text { width: 22; text: (row * 16).toString(16).padStart(2, "0"); color: Theme.muted
                           font { family: Theme.mono; pixelSize: 9 } }
                    Repeater {
                        model: 16
                        delegate: Rectangle {
                            required property int index
                            readonly property int addr: parent.row * 16 + index
                            readonly property string state: root.scanner.cells[addr] || ""
                            width: 19; height: 15; radius: 3
                            color: state === "dev" ? Theme.orange : "transparent"
                            Text {
                                anchors.centerIn: parent
                                text: parent.state === "dev" ? parent.addr.toString(16).padStart(2, "0")
                                     : parent.state === "busy" ? "UU"
                                     : (parent.addr < 3 || parent.addr > 0x77) ? "" : "··"
                                color: parent.state === "dev" ? Theme.ink : parent.state === "busy" ? Theme.muted : Theme.inactive
                                font { family: Theme.mono; pixelSize: 9; weight: parent.state ? Font.Bold : Font.Normal }
                            }
                        }
                    }
                }
            }
        }

        Column {
            anchors { left: parent.left; right: parent.right; top: grid.bottom; margins: 12; topMargin: 12 }
            spacing: 4
            Text {
                visible: !root.scanner.scanned && !root.scanner.scanning
                width: parent.width
                wrapMode: Text.Wrap
                text: root.scanner.lastError.length > 0 ? root.scanner.lastError
                      : qsTr("Tarama yalnız istenince yapılır. Sürücüsü bağlı adresler (UU) yoklanmaz.")
                color: root.scanner.lastError.length > 0 ? Theme.danger : Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
            Text {
                visible: root.scanner.scanned && root.scanner.found.length === 0
                text: qsTr("Yanıt veren aygıt yok.")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
            Repeater {
                model: root.scanner.found
                delegate: Text {
                    required property var modelData
                    text: modelData.hex + "   " + (modelData.guess ? qsTr("olası: %1").arg(modelData.guess) : qsTr("bilinmiyor"))
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }
        }
    }

    Rectangle {
        anchors { left: busPanel.right; right: parent.right; top: parent.top; bottom: parent.bottom; margins: 8 }
        radius: 8
        color: Theme.panel
        border.color: Theme.border
        Column {
            anchors { fill: parent; margins: 12 }
            spacing: 8
            Text { text: qsTr("PWM"); color: Theme.muted; font { family: Theme.mono; pixelSize: 11 } }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("Başlıktaki donanım PWM'i (GPIO12, 13, 18, 19) açık değil. Açmak için /boot/firmware/config.txt dosyasına dtoverlay=pwm-2chan eklenip cihaz yeniden başlatılmalı.")
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 11 }
            }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("pwmchip0 fanı sürüyor; bu panel ona dokunmaz.")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10 }
            }
        }
    }
}
