import QtQuick

// Block spectrum: one bar per band, split into cells by a static grid on
// top, with an amber peak cell that falls slowly.
Item {
    id: root

    property var levels: []
    property var peaks: []
    property int rows: 12

    readonly property int bands: Math.max(1, levels.length)
    readonly property real cellW: width / bands
    readonly property real cellH: height / rows

    // Unlit cells behind the bars.
    Rectangle { anchors.fill: parent; color: Vfd.unlit }

    Repeater {
        model: root.levels.length
        delegate: Item {
            required property int index
            readonly property real level: root.levels[index] || 0
            readonly property real peak: root.peaks[index] || 0
            x: index * root.cellW
            width: root.cellW
            height: root.height

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: Math.round(parent.level * root.rows) * root.cellH
                color: Vfd.lit
            }
            Rectangle {
                visible: parent.peak > 0.02
                width: parent.width
                height: root.cellH
                y: root.height - Math.max(1, Math.ceil(parent.peak * root.rows)) * root.cellH
                color: Vfd.amber
            }
        }
    }

    // Grid of glass between the cells.
    Repeater {
        model: root.rows - 1
        delegate: Rectangle {
            required property int index
            y: (index + 1) * root.cellH - 1
            width: root.width
            height: 2
            color: Vfd.glass
        }
    }
    Repeater {
        model: root.bands - 1
        delegate: Rectangle {
            required property int index
            x: (index + 1) * root.cellW - 1
            width: 2
            height: root.height
            color: Vfd.glass
        }
    }
}
