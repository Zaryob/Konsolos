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
        radius: 8
        color: Vfd.panel
        border.color: Vfd.lit
        MouseArea { anchors.fill: parent }
    }

    Column {
        id: list
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 8

        Item {
            width: parent.width
            height: 14
            Text {
                text: qsTr("ÇIKIŞ SEÇ")
                color: Vfd.litSoft
                font { family: Vfd.mono; pixelSize: 11; letterSpacing: 2 }
            }
            Text {
                anchors.right: parent.right
                visible: root.sound.current.bluetooth === true
                text: root.sound.current.delay > 0 ? qsTr("≈ %1 ms").arg(root.sound.current.delay) : qsTr("≈ 200 ms (tahmin)")
                color: Theme.accent
                font { family: Vfd.mono; pixelSize: 10 }
            }
        }
        Repeater {
            model: root.sound.outputs
            Rectangle {
                id: row
                required property var modelData
                required property int index
                readonly property bool chosen: index === root.index
                width: list.width
                height: 40
                radius: 6
                color: modelData.current ? Qt.alpha(Vfd.lit, 0.12) : "transparent"
                border { width: chosen ? 2 : 1; color: chosen ? Vfd.lit : Vfd.line }

                KIcon {
                    id: icon
                    anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                    name: row.modelData.bluetooth ? "audio" : "speaker"
                    size: 16
                    color: row.modelData.current ? Vfd.lit : Vfd.litSoft
                }
                Column {
                    anchors { left: icon.right; leftMargin: 10; right: mark.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    spacing: 2
                    Text {
                        width: parent.width
                        text: String(row.modelData.label).toLocaleUpperCase(Qt.locale())
                        elide: Text.ElideRight
                        color: Vfd.lit
                        font { family: Vfd.mono; pixelSize: 12; weight: Font.Bold }
                    }
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        text: {
                            if (!row.modelData.bluetooth)
                                return qsTr("DAHİLİ")
                            const parts = ["BLUETOOTH"]
                            if (row.modelData.codec) parts.push(row.modelData.codec)
                            if (MediaStatus.headsetBattery >= 0) parts.push(qsTr("PİL %%1").arg(MediaStatus.headsetBattery))
                            return parts.join(" · ")
                        }
                        color: Vfd.litSoft
                        font { family: Vfd.mono; pixelSize: 9 }
                    }
                }
                Rectangle {
                    id: mark
                    anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                    visible: row.modelData.current
                    width: 9; height: 9; radius: 5
                    color: Vfd.lit
                }
                MouseArea { anchors.fill: parent; onClicked: root.choose(row.index) }
            }
        }
    }
}
