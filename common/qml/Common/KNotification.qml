import QtQuick
import Konsolos.Common

// View of the notification queue: slides down from the top, stays a few
// seconds, then shows the next one. Tap to dismiss. The queue lives in the
// Notifier singleton.
Item {
    id: root

    // Distance from the top edge (just below the status bar).
    property real topMargin: 28

    readonly property color tone: Notifier.kind === "error" ? Theme.danger
                                : Notifier.kind === "warn" ? Theme.accent
                                : Notifier.kind === "ok" ? Theme.ok
                                : Theme.sky
    readonly property string icon: Notifier.category === "battery" ? "battery"
                                 : Notifier.category === "temperature" ? "thermometer"
                                 : Notifier.category === "bluetooth" ? "bluetooth"
                                 : "bell"

    anchors.fill: parent

    Rectangle {
        id: pill
        anchors.horizontalCenter: parent.horizontalCenter
        y: Notifier.showing ? root.topMargin : -height - 8
        width: Math.min(row.implicitWidth + 28, root.width - 40)
        height: 34
        radius: 8
        color: Qt.tint(Theme.sheetBg, Qt.rgba(root.tone.r, root.tone.g, root.tone.b, 0.12))
        border.width: 1
        border.color: root.tone
        visible: y > -height

        Behavior on y { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }

        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8

            KIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: root.icon
                size: 16
                color: root.tone
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, root.width - 120)
                text: Notifier.text
                elide: Text.ElideRight
                color: Theme.text
                font { family: Theme.mono; pixelSize: 12; weight: Font.Medium }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: Notifier.pending > 0
                text: "+" + Notifier.pending
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        TapHandler { onTapped: Notifier.dismiss() }
    }
}
