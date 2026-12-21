import QtQuick

// "mm:ss" (or "h:mm:ss") in seven-segment digits.
Row {
    id: root

    property real seconds: 0
    property bool showHours: false
    property real digitWidth: 28
    property real digitHeight: 50
    property color onColor: Vfd.lit
    property color offColor: Vfd.unlit

    readonly property string text: {
        const s = Math.max(0, Math.floor(root.seconds))
        const h = Math.floor(s / 3600)
        const m = Math.floor((s % 3600) / 60)
        const sec = s % 60
        const two = (n) => (n < 10 ? "0" : "") + n
        return (root.showHours ? two(h) + ":" + two(m) : two(Math.min(99, Math.floor(s / 60)))) + ":" + two(sec)
    }

    spacing: digitWidth * 0.22

    Repeater {
        model: root.text.length
        delegate: Item {
            required property int index
            readonly property string ch: root.text.charAt(index)
            width: ch === ":" ? root.digitWidth * 0.3 : root.digitWidth
            height: root.digitHeight

            SegmentDigit {
                visible: parent.ch !== ":"
                anchors.fill: parent
                digit: parent.ch
                onColor: root.onColor
                offColor: root.offColor
            }
            Column {
                visible: parent.ch === ":"
                anchors.centerIn: parent
                spacing: root.digitHeight * 0.3
                Repeater {
                    model: 2
                    Rectangle {
                        width: root.digitWidth * 0.18
                        height: width
                        radius: width / 2
                        color: root.onColor
                    }
                }
            }
        }
    }
}
