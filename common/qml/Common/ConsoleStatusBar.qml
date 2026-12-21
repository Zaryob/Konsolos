import QtQuick
import Konsolos.Common

// Konsol üst durum çubuğu: başlık, saat, pil. Ayırıcı çizgi yok.
// Zemin varsayılan retroBg; oyun üzerinde "transparent" verilebilir.
Rectangle {
    id: root
    //: Konsol durum çubuğu başlığı
    property string title: qsTr("KONSOL")
    property SystemInfo info

    height: Theme.retroStatusBarHeight
    color: Theme.retroBg

    function batteryText() {
        if (!info)
            return ""
        if (info.batteryPercent < 0)
            //: Pil durumu okunamadı
            return qsTr("pil ?")
        return (info.charging ? "⚡" : "") + "%" + info.batteryPercent
    }

    Text {
        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
        text: root.title
        color: Theme.retroAccentSoft
        font { family: Theme.display; pixelSize: 12; bold: true; letterSpacing: 1 }
    }

    Text {
        id: clock
        anchors.centerIn: parent
        color: Theme.retroSoft
        font { family: Theme.sans; pixelSize: 12 }
        text: Qt.formatTime(new Date(), "HH:mm")
        Timer {
            interval: 5000; running: true; repeat: true
            onTriggered: clock.text = Qt.formatTime(new Date(), "HH:mm")
        }
    }

    Row {
        anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
        spacing: 8

        // Pil simgesi: dış çerçeve + dolu kısım
        Item {
            width: 22; height: 12
            anchors.verticalCenter: parent.verticalCenter
            visible: root.info && root.info.batteryPercent >= 0
            Rectangle {
                width: 20; height: 12; radius: 2
                color: "transparent"; border.color: Theme.retroSoft; border.width: 1.5
                Rectangle {
                    x: 2; y: 2; height: 8
                    width: root.info ? Math.max(1, 16 * root.info.batteryPercent / 100) : 0
                    color: root.info && root.info.batteryPercent <= 15 ? Theme.danger : Theme.retroSoft
                }
            }
            Rectangle { x: 20; y: 4; width: 2; height: 4; color: Theme.retroSoft }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.batteryText()
            color: Theme.retroSoft
            font { family: Theme.sans; pixelSize: 12 }
        }
    }
}
