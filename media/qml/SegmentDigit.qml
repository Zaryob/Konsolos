import QtQuick

// One seven-segment digit. Unlit segments stay faintly visible, like a VFD
// where "8" is always behind the glass.
Item {
    id: root

    property string digit: "8"
    property color onColor: Vfd.lit
    property color offColor: Vfd.unlit
    property real thickness: Math.max(2, width * 0.16)

    // a b c d e f g
    readonly property var map: ({
        "0": [1, 1, 1, 1, 1, 1, 0], "1": [0, 1, 1, 0, 0, 0, 0], "2": [1, 1, 0, 1, 1, 0, 1],
        "3": [1, 1, 1, 1, 0, 0, 1], "4": [0, 1, 1, 0, 0, 1, 1], "5": [1, 0, 1, 1, 0, 1, 1],
        "6": [1, 0, 1, 1, 1, 1, 1], "7": [1, 1, 1, 0, 0, 0, 0], "8": [1, 1, 1, 1, 1, 1, 1],
        "9": [1, 1, 1, 1, 0, 1, 1], "-": [0, 0, 0, 0, 0, 0, 1], " ": [0, 0, 0, 0, 0, 0, 0]
    })
    readonly property var lit: map[digit] !== undefined ? map[digit] : map[" "]
    readonly property real t: thickness
    readonly property real half: (height - t) / 2

    implicitWidth: 28
    implicitHeight: 50

    // x, y, w, h of each segment
    readonly property var segs: [
        [t, 0, width - 2 * t, t],                        // a
        [width - t, t, t, half - t / 2],                 // b
        [width - t, half + t, t, half - t / 2],          // c
        [t, height - t, width - 2 * t, t],               // d
        [0, half + t, t, half - t / 2],                  // e
        [0, t, t, half - t / 2],                         // f
        [t, half, width - 2 * t, t]                      // g
    ]

    Repeater {
        model: 7
        delegate: Rectangle {
            required property int index
            x: root.segs[index][0]
            y: root.segs[index][1]
            width: root.segs[index][2]
            height: root.segs[index][3]
            radius: root.t / 2
            color: root.lit[index] ? root.onColor : root.offColor
        }
    }
}
