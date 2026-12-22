import QtQuick
import Konsolos.Common

// ◀ value ▶ chooser; ◀▶ change it when focused.
FocusScope {
    id: root
    property var model: []
    property int currentIndex: 0
    readonly property var currentValue: model[currentIndex]
    signal activated(int index)

    function step(d) {
        if (model.length === 0) return
        currentIndex = (currentIndex + d + model.length) % model.length
        activated(currentIndex)
    }

    implicitWidth: Math.max(110, label.implicitWidth + 50)
    implicitHeight: 30
    Keys.onLeftPressed: step(-1)
    Keys.onRightPressed: step(1)

    Rectangle {
        anchors.fill: parent
        radius: 6
        color: Theme.panel
        border.color: root.activeFocus ? Theme.accent : Theme.border
    }
    Text { anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
           text: "◀"; color: Theme.muted; font.pixelSize: 11
           TapHandler { onTapped: root.step(-1) } }
    Text { id: label; anchors.centerIn: parent; text: String(root.currentValue ?? "")
           color: Theme.text; font { family: Theme.mono; pixelSize: 12; weight: Font.Bold } }
    Text { anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
           text: "▶"; color: Theme.muted; font.pixelSize: 11
           TapHandler { onTapped: root.step(1) } }
}
