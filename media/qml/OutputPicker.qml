import QtQuick
import Konsolos.Common
import Konsolos.Media

// Chooses where the sound goes: ▲▼ moves, A confirms, B closes.
FocusScope {
    id: root

    required property AudioOutputs sound
    property int index: 0

    signal done()

    function open() {
        root.sound.refresh()
        root.index = Math.max(0, root.sound.outputs.findIndex((o) => o.current))
        root.visible = true
    }
    function choose(i) {
        const output = root.sound.outputs[i]
        if (output && !output.current)
            root.sound.select(output.id)
        root.done()
    }

    width: 300
    height: list.implicitHeight + 24

    Keys.onPressed: (event) => {
        const count = Math.max(1, root.sound.outputs.length)
        if (event.key === Qt.Key_Up)
            root.index = (root.index - 1 + count) % count
        else if (event.key === Qt.Key_Down)
            root.index = (root.index + 1) % count
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space)
            root.choose(root.index)
        else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Y)
            root.done()
        else
            return
        event.accepted = true
    }

    Rectangle {
        anchors.fill: parent
        radius: 9
        color: Theme.sheetBg
        border.color: Theme.border
        MouseArea { anchors.fill: parent }
    }

    Column {
        id: list
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 6

        Item {
            width: parent.width
            height: 16
            Text {
                text: qsTr("SES ÇIKIŞI")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
            }
            Text {
                anchors.right: parent.right
                visible: root.sound.current.bluetooth === true
                text: root.sound.current.delay > 0 ? qsTr("gecikme ≈ %1 ms").arg(root.sound.current.delay) : qsTr("gecikme ≈ 200 ms (tahmin)")
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 10 }
            }
        }
        Repeater {
            model: root.sound.outputs
            KListRow {
                id: row
                required property var modelData
                required property int index
                width: list.width
                kind: "media"
                rowHeight: 40
                selected: index === root.index
                title: modelData.label
                subtitle: {
                    if (!modelData.bluetooth)
                        return qsTr("dahili")
                    const parts = ["Bluetooth"]
                    if (modelData.codec) parts.push(modelData.codec)
                    if (MediaStatus.headsetBattery >= 0) parts.push(qsTr("pil %%1").arg(MediaStatus.headsetBattery))
                    return parts.join(" · ")
                }
                tag: modelData.current ? qsTr("seçili") : ""
                onClicked: root.choose(row.index)
            }
        }
    }
}
