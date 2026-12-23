import QtQuick
import Konsolos.Common

// Shown while nothing has been paired yet.
Row {
    id: root

    property bool scanning: false
    property int seconds: 0
    property int found: 0

    readonly property color appColor: Theme.appColor("network")

    spacing: 24

    Item {
        anchors.verticalCenter: parent.verticalCenter
        width: 92; height: 92

        Repeater {
            model: [92, 62, 32, 6]
            Rectangle {
                required property int modelData
                anchors.centerIn: parent
                width: modelData; height: modelData; radius: modelData / 2
                color: modelData === 6 ? root.appColor : "transparent"
                border { width: 1; color: Qt.alpha(root.appColor, modelData === 32 ? 0.9 : 0.4) }
            }
        }
        Item {
            anchors.fill: parent
            visible: root.scanning
            Rectangle { x: 46; y: 45; width: 45; height: 2; color: root.appColor }
            RotationAnimator on rotation {
                running: root.scanning && root.visible
                from: 0; to: 360; duration: 2400; loops: Animation.Infinite
            }
        }
    }

    Column {
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8

        Text {
            text: qsTr("Henüz eşlenmiş cihaz yok")
            color: Theme.text
            font { family: Theme.mono; pixelSize: 14; bold: true }
        }
        Text {
            width: 220
            wrapMode: Text.Wrap
            text: qsTr("Kulaklığı eşleme kipine alın. Bulunanlar aşağıda belirir.")
            color: Theme.textSoft
            lineHeight: 1.2
            font { family: Theme.mono; pixelSize: 11 }
        }
        Text {
            text: root.scanning ? qsTr("taranıyor · 0:%1 / 0:30").arg(String(root.seconds).padStart(2, "0"))
                                : root.found > 0 ? qsTr("Tarama bitti") : qsTr("Cihaz bulunamadı · Y ile yeniden tarayın")
            color: root.scanning ? root.appColor : Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }
}
