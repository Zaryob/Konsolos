import QtQuick
import Konsolos.Common

// A level in the quick settings: icon, name, slider and value.
Rectangle {
    id: root

    property string icon
    property string label
    property string valueText
    property int percent: 0
    property bool available: true
    property bool dimmed: false
    property bool current: false

    // Touched or dragged to this place.
    signal moved(int percent)

    height: 56
    radius: 10
    opacity: root.available ? 1 : 0.45
    color: root.current ? Theme.accentTint : Theme.panel
    border { width: 2; color: root.current ? Theme.accent : Theme.border }

    KIcon {
        id: sign
        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
        name: root.icon
        size: 18
        color: root.dimmed ? Theme.muted : Theme.accent
    }
    Text {
        id: name
        anchors { left: sign.right; leftMargin: 12; verticalCenter: parent.verticalCenter }
        // The same for both rows, so that the sliders line up.
        width: Math.max(implicitWidth, 80)
        text: root.label
        color: Theme.text
        font { family: Theme.mono; pixelSize: 14; bold: true }
    }
    Item {
        id: track
        anchors { left: name.right; leftMargin: 20; right: value.left; rightMargin: 16
                  verticalCenter: parent.verticalCenter }
        height: 40
        readonly property real part: root.available ? root.percent / 100 : 0
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width; height: 6; radius: 3
            color: Theme.keycap
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * track.part; height: 6; radius: 3
            color: root.dimmed ? Theme.muted : Theme.accent
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            x: (parent.width - width) * track.part
            width: 14; height: 14; radius: 7
            color: root.dimmed ? Theme.muted : Theme.accent
        }
        MouseArea {
            anchors.fill: parent
            enabled: root.available
            preventStealing: true
            function set(x) { root.moved(Math.round(Math.max(0, Math.min(1, x / width)) * 100)) }
            onPressed: (mouse) => set(mouse.x)
            onPositionChanged: (mouse) => set(mouse.x)
        }
    }
    Text {
        id: value
        anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
        width: 52
        horizontalAlignment: Text.AlignRight
        text: root.valueText
        color: Theme.text
        font { family: Theme.mono; pixelSize: 13; bold: true }
    }
}
