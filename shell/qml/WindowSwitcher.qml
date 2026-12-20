import QtQuick
import PT35

// SELECT basılıyken sol/sağ ile açılan pencere seçici.
// Geçici sade görünüm; son biçimi tasarımcılar verecek.
Item {
    id: root
    z: 25
    visible: active

    property var windowsModel: null      // Main.qml'deki 'windows' ListModel
    property int currentWindow: -1
    property bool homeVisible: true
    property bool active: false
    property int selected: 0             // 0 ana ekran, i+1 -> i. pencere

    signal activated(int index)          // -1 ana ekran

    readonly property int entries: (windowsModel ? windowsModel.count : 0) + 1

    function titleAt(i) {
        if (i <= 0)
            return qsTr("Ana ekran")
        const row = windowsModel.get(i - 1)
        return row && row.title ? row.title : qsTr("Pencere %1").arg(i)
    }

    function step(dir) {
        if (!active) {
            active = true
            selected = homeVisible ? 0 : currentWindow + 1
            if (selected < 0 || selected >= entries)
                selected = 0
        }
        selected = (selected + dir + entries) % entries
    }

    function commit() {
        if (!active)
            return
        const chosen = selected - 1
        active = false
        activated(chosen)
    }

    function cancel() {
        active = false
    }

    Rectangle {
        id: panel
        anchors.centerIn: parent
        width: 280
        height: list.implicitHeight + 24
        radius: 14
        color: Theme.panel
        border.width: 1
        border.color: Theme.border

        Column {
            id: list
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
            spacing: 4

            Repeater {
                model: root.entries
                delegate: Rectangle {
                    id: row
                    required property int index
                    width: list.width
                    height: 30
                    radius: 8
                    color: row.index === root.selected ? Theme.accent : "transparent"

                    Text {
                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                        verticalAlignment: Text.AlignVCenter
                        text: root.titleAt(row.index)
                        elide: Text.ElideRight
                        color: row.index === root.selected ? Theme.bg : Theme.text
                        font { family: Theme.mono; pixelSize: 13 }
                    }
                }
            }
        }
    }
}
