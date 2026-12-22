import QtQuick
import Konsolos.Common

// Horizontal slider; ◀▶ move it by `step` when focused.
FocusScope {
    id: root
    property real from: 0
    property real to: 100
    property real value: 0
    property real step: 5
    property color accent: Theme.accent
    signal moved(real value)

    function set(v) {
        const c = Math.max(from, Math.min(to, v))
        if (c !== value) { value = c; moved(c) }
    }

    implicitWidth: 160
    implicitHeight: 24
    Keys.onLeftPressed: set(value - step)
    Keys.onRightPressed: set(value + step)

    readonly property real fraction: to > from ? (value - from) / (to - from) : 0

    Rectangle { id: track; anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: 6; radius: 3; color: Theme.keycap }
    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: track.width * root.fraction; height: 6; radius: 3; color: root.accent }
    Rectangle {
        width: 16; height: 16; radius: 8
        x: (root.width - width) * root.fraction
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.text
        border.width: root.activeFocus ? 2 : 0
        border.color: root.accent
    }
    DragHandler {
        target: null
        xAxis.enabled: true
        onCentroidChanged: if (active) root.set(root.from + (root.to - root.from) * Math.max(0, Math.min(1, centroid.position.x / root.width)))
    }
}
