import QtQuick
import Konsolos.Common

// Why Bluetooth cannot be used, found by checking the switch, the service and the adapter.
Item {
    id: root

    // BluetoothState.problem
    property string problem: ""
    signal fixRequested()

    readonly property color appColor: Theme.appColor("network")
    readonly property bool canFix: root.problem !== "blocked-hard"
    readonly property string fixLabel: root.problem === "blocked" ? qsTr("Engeli kaldır")
                                     : root.problem === "service" ? qsTr("Hizmeti başlat") : qsTr("Yeniden dene")
    readonly property var checks: {
        const blocked = root.problem.startsWith("blocked")
        return [
            { "title": qsTr("Telsiz"), "failed": blocked, "known": true,
              "text": root.problem === "blocked-hard" ? qsTr("donanım anahtarıyla kapatılmış")
                    : blocked ? qsTr("yazılımla engellenmiş") : qsTr("engel yok") },
            { "title": qsTr("Bluetooth hizmeti"), "failed": root.problem === "service", "known": !blocked,
              "text": root.problem === "service" ? qsTr("bluetooth.service çalışmıyor") : "bluetooth.service" },
            { "title": qsTr("Adaptör"), "failed": root.problem === "adapter", "known": root.problem === "adapter",
              "text": root.problem === "adapter" ? qsTr("bulunamadı") : "hci0" }
        ]
    }
    readonly property var help: [
        { "title": qsTr("Cihaz yanıt vermiyor"), "text": qsTr("Kapalı ya da uzakta. Kulaklığı açıp yeniden deneyin.") },
        { "title": qsTr("Eşleme reddedildi"), "text": qsTr("Kulaklık başka cihazı hatırlıyor olabilir. Unutup yeniden eşleyin.") },
        { "title": qsTr("Bağlı ama ses yok"), "text": qsTr("SES ÇIKIŞI listesinden kulaklığı seçin.") }
    ]

    Column {
        id: column
        anchors { left: parent.left; top: parent.top; leftMargin: 12; topMargin: 12 }
        width: 412
        spacing: 8

        Row {
            spacing: 12
            bottomPadding: 4
            KIcon { anchors.verticalCenter: parent.verticalCenter; name: "warning"; color: Theme.danger; size: 24 }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Bluetooth açılamadı")
                color: Theme.text
                font { family: Theme.mono; pixelSize: 15; bold: true }
            }
        }
        Repeater {
            model: root.checks
            Rectangle {
                id: check
                required property var modelData
                width: column.width
                height: 42
                radius: 7
                color: modelData.failed ? Qt.tint(Theme.panel, Qt.alpha(Theme.danger, 0.25)) : Theme.panel
                border { width: 1; color: modelData.failed ? Theme.danger : Theme.border }

                Column {
                    anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
                    spacing: 2
                    Text { text: check.modelData.title; color: Theme.text; font { family: Theme.mono; pixelSize: 12; bold: true } }
                    Text { text: check.modelData.text; color: Theme.textSoft; font { family: Theme.mono; pixelSize: 10 } }
                }
                Text {
                    anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                    text: check.modelData.failed ? qsTr("sorun burada") : check.modelData.known ? qsTr("sorun yok") : qsTr("bakılmadı")
                    color: check.modelData.failed ? Theme.danger : Theme.muted
                    font { family: Theme.mono; pixelSize: 10 }
                }
            }
        }
        Rectangle {
            visible: root.canFix
            width: 200; height: 32; radius: 7
            color: root.appColor
            Text {
                anchors.centerIn: parent
                text: root.fixLabel
                color: Theme.ink
                font { family: Theme.mono; pixelSize: 12; bold: true }
            }
            MouseArea { anchors.fill: parent; onClicked: root.fixRequested() }
        }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            text: qsTr("Ayrıntı: Sistem › Servisler, bluetooth")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 10 }
        }
    }

    Rectangle {
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: 204
        color: Theme.panel
        Rectangle { width: 1; height: parent.height; color: Theme.divider }

        Column {
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
            spacing: 8
            Text {
                text: qsTr("BAĞLANTI HATALARI")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
            }
            Repeater {
                model: root.help
                Column {
                    id: tip
                    required property var modelData
                    width: parent.width
                    spacing: 3
                    bottomPadding: 6
                    Text { text: tip.modelData.title; color: Theme.text; font { family: Theme.mono; pixelSize: 11; bold: true } }
                    Text {
                        width: tip.width
                        wrapMode: Text.Wrap
                        text: tip.modelData.text
                        color: Theme.textSoft
                        lineHeight: 1.2
                        font { family: Theme.mono; pixelSize: 10 }
                    }
                }
            }
        }
    }
}
