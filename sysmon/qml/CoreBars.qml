import QtQuick
import Konsolos.System
import Konsolos.Common

// Çekirdek başına kullanım çubukları; değerler yüzde (0..100).
Row {
    id: root

    property var usage: []
    property color barColor: Theme.appColor("system")
    property int barHeight: 30

    readonly property int coreCount: root.usage && root.usage.length !== undefined ? root.usage.length : 0

    spacing: 5

    Repeater {
        model: root.usage

        delegate: Column {
            id: core

            required property int index
            required property var modelData

            readonly property real ratio: Math.max(0, Math.min(1, Number(modelData) / 100))

            width: root.coreCount > 0
                   ? (root.width - root.spacing * (root.coreCount - 1)) / root.coreCount
                   : 0
            spacing: 3

            Rectangle {
                width: parent.width
                height: root.barHeight
                radius: 3
                color: Theme.border
                clip: true

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: Math.max(2, parent.height * core.ratio)
                    radius: 3
                    color: root.barColor
                }
            }

            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: core.index
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10 }
            }
        }
    }
}
