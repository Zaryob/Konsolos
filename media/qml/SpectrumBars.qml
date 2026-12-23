import QtQuick
import Konsolos.Common

// Spectrum: one bar per band, with a peak line that falls slowly.
Item {
    id: root

    property var levels: []
    property var peaks: []

    readonly property int bands: Math.max(1, levels.length)
    readonly property real cellW: width / bands

    Repeater {
        model: root.levels.length
        delegate: Item {
            id: band
            required property int index
            readonly property real level: Math.min(1, root.levels[index] || 0)
            readonly property real peak: Math.min(1, root.peaks[index] || 0)
            x: index * root.cellW
            width: root.cellW - 3
            height: root.height

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: Math.max(2, band.level * root.height)
                radius: 2
                color: band.level > 0.02 ? Theme.appColor("media") : Theme.keycap
            }
            Rectangle {
                visible: band.peak > 0.02
                width: parent.width
                height: 2
                y: Math.min(root.height - 2, root.height * (1 - band.peak) - 3)
                color: Theme.textSoft
            }
        }
    }
}
