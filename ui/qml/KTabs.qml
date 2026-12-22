import QtQuick
import Konsolos.Common

// Tabs next to the title; L and R chips around them, like the built-in apps.
Row {
    id: root
    property var model: []
    property int current: 0
    property color accent: Theme.accent
    signal selected(int index)

    visible: model.length > 1
    spacing: 6

    KKeyChip { key: "L"; anchors.verticalCenter: parent.verticalCenter }
    Repeater {
        model: root.model
        delegate: Rectangle {
            required property var modelData
            required property int index
            readonly property bool on: index === root.current
            height: 24
            width: label.implicitWidth + 18
            radius: 6
            color: on ? Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.14) : "transparent"
            border.width: on ? 1 : 0
            border.color: root.accent
            Text {
                id: label
                anchors.centerIn: parent
                text: parent.modelData
                color: parent.on ? root.accent : Theme.textSoft
                font { family: Theme.mono; pixelSize: 12; weight: parent.on ? Font.Bold : Font.Normal }
            }
            TapHandler { onTapped: root.selected(parent.index) }
        }
    }
    KKeyChip { key: "R"; anchors.verticalCenter: parent.verticalCenter }
}
