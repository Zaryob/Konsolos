import QtQuick
import Konsolos.Common

// Bottom key hint bar; entries flagged with trailing go to the right edge.
Rectangle {
    id: root
    property var model: []
    property int sideMargin: 12
    property int itemSpacing: 14

    readonly property var leadingModel: filter(false)
    readonly property var trailingModel: filter(true)

    function filter(trailing) {
        var out = []
        var items = root.model
        if (!items || items.length === undefined)
            return out
        for (var i = 0; i < items.length; ++i) {
            var hint = items[i]
            if (!hint)
                continue
            if ((hint.trailing === true) === trailing)
                out.push(hint)
        }
        return out
    }

    implicitHeight: Theme.kHintBarHeight
    height: Theme.kHintBarHeight
    color: Theme.bar

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.divider
    }

    Row {
        id: leadingRow
        anchors { left: parent.left; leftMargin: root.sideMargin; verticalCenter: parent.verticalCenter }
        spacing: root.itemSpacing
        Repeater {
            model: root.leadingModel
            delegate: Row {
                required property var modelData
                spacing: 6

                // Tapping a hint is the same as pressing the key.
                TapHandler {
                    enabled: modelData && KeyTap.canSend(String(modelData.key))
                    margin: 7
                    onTapped: KeyTap.send(String(modelData.key))
                }
                KKeyChip {
                    anchors.verticalCenter: parent.verticalCenter
                    key: modelData && modelData.key !== undefined ? String(modelData.key) : ""
                    accent: modelData && modelData.accent === true
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: modelData && modelData.label !== undefined
                    text: modelData && modelData.label !== undefined ? String(modelData.label) : ""
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }
            }
        }
    }

    Row {
        id: trailingRow
        anchors { right: parent.right; rightMargin: root.sideMargin; verticalCenter: parent.verticalCenter }
        spacing: root.itemSpacing
        Repeater {
            model: root.trailingModel
            delegate: Row {
                required property var modelData
                spacing: 6

                // Tapping a hint is the same as pressing the key.
                TapHandler {
                    enabled: modelData && KeyTap.canSend(String(modelData.key))
                    margin: 7
                    onTapped: KeyTap.send(String(modelData.key))
                }
                KKeyChip {
                    anchors.verticalCenter: parent.verticalCenter
                    key: modelData && modelData.key !== undefined ? String(modelData.key) : ""
                    accent: modelData && modelData.accent === true
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: modelData && modelData.label !== undefined
                    text: modelData && modelData.label !== undefined ? String(modelData.label) : ""
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }
            }
        }
    }
}
