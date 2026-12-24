import QtQuick
import Konsolos.Common

// Shown for a moment when a key of the keyboard changes the volume or the brightness.
Rectangle {
    id: root

    property string icon
    property int percent: 0
    property string valueText: qsTr("%%1").arg(root.percent)
    property bool dimmed: false

    function show() { hideTimer.restart() }

    visible: hideTimer.running
    width: 260
    height: 44
    radius: 10
    color: Theme.sheetBg
    border { width: 2; color: Theme.border }

    Timer { id: hideTimer; interval: 1500 }

    KIcon {
        id: sign
        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
        name: root.icon
        size: 18
        color: root.dimmed ? Theme.muted : Theme.accent
    }
    Rectangle {
        id: track
        anchors { left: sign.right; leftMargin: 14; right: value.left; rightMargin: 10
                  verticalCenter: parent.verticalCenter }
        height: 6
        radius: 3
        color: Theme.keycap
        Rectangle {
            width: parent.width * Math.max(0, Math.min(100, root.percent)) / 100
            height: parent.height
            radius: 3
            color: root.dimmed ? Theme.muted : Theme.accent
        }
    }
    Text {
        id: value
        anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
        width: 50
        horizontalAlignment: Text.AlignRight
        text: root.valueText
        color: Theme.text
        font { family: Theme.mono; pixelSize: 13; bold: true }
    }
}
