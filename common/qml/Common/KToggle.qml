import QtQuick
import Konsolos.Common

// On/off switch; Space, Return and Enter toggle it when focused.
Item {
    id: root

    property bool checked: false
    property string kind: "system"
    property bool enabled: true

    signal toggled(bool checked)

    readonly property color appColor: Theme.appColor(root.kind)

    implicitWidth: 30
    implicitHeight: 16
    activeFocusOnTab: true
    opacity: enabled ? 1 : 0.45

    function toggle() {
        if (!root.enabled)
            return
        root.checked = !root.checked
        root.toggled(root.checked)
    }

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: root.checked ? root.appColor : Theme.keycap
        // The outline keeps a switch that is off visible in light themes too.
        border.width: root.checked ? 0 : 1
        border.color: Theme.muted
        Behavior on color { ColorAnimation { duration: 80 } }

        Rectangle {
            width: 12; height: 12; radius: 6
            y: 2
            x: root.checked ? parent.width - width - 2 : 2
            color: root.checked ? Theme.bg : Theme.muted
            Behavior on x { NumberAnimation { duration: 80 } }
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: height / 2
        color: "transparent"
        border.width: 1
        border.color: root.appColor
        visible: root.activeFocus
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.toggle()
    }

    Keys.onSpacePressed: (event) => {
        root.toggle()
        event.accepted = true
    }
    Keys.onReturnPressed: (event) => {
        root.toggle()
        event.accepted = true
    }
    Keys.onEnterPressed: (event) => {
        root.toggle()
        event.accepted = true
    }
}
