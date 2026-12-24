import QtQuick
import Konsolos.Common

// Rows of settings. ▲▼ chooses one, ◀▶ changes its value, A switches it or starts what it does.
FocusScope {
    id: root

    // {id, title, hint, value, percent, on, action}: `percent` draws a bar, `on` a switch,
    // `action` marks a row that only does something.
    property var rows: []
    property string current: root.rows.length > 0 ? root.rows[0].id : ""
    readonly property var row: root.rows.find((r) => r.id === root.current) || null

    signal changed(string id, int direction)
    signal activated(string id)

    readonly property var hints: [{ "key": "▲▼", "label": qsTr("Seç") }]
        .concat(root.row && root.row.value !== undefined ? [{ "key": "◀▶", "label": qsTr("Değiştir") }] : [])
        .concat(root.row && root.row.on !== undefined ? [{ "key": "A", "label": qsTr("Aç/kapat") }] : [])
        .concat(root.row && root.row.action ? [{ "key": "A", "label": root.row.action }] : [])

    function focusList() { list.forceActiveFocus() }

    function move(delta) {
        const at = root.rows.findIndex((r) => r.id === root.current)
        root.current = root.rows[Math.max(0, Math.min(root.rows.length - 1, at + delta))].id
    }

    onRowsChanged: {
        if (root.rows.length > 0 && !root.rows.some((r) => r.id === root.current)) root.current = root.rows[0].id
    }

    ListView {
        id: list
        anchors { fill: parent; margins: 12 }
        clip: true
        focus: true
        spacing: 6
        // The number, not the rows: a new value must not build the list again.
        model: root.rows.length
        currentIndex: root.rows.findIndex((r) => r.id === root.current)
        highlightMoveDuration: 80

        Keys.onPressed: (event) => {
            switch (event.key) {
            case Qt.Key_Up: root.move(-1); break
            case Qt.Key_Down: root.move(1); break
            case Qt.Key_Left: if (root.row && root.row.value !== undefined) root.changed(root.current, -1); break
            case Qt.Key_Right: if (root.row && root.row.value !== undefined) root.changed(root.current, 1); break
            case Qt.Key_Return:
            case Qt.Key_Enter:
            case Qt.Key_Space: if (!event.isAutoRepeat) root.activated(root.current); break
            default: return
            }
            event.accepted = true
        }

        delegate: Rectangle {
            id: cell
            required property int index
            readonly property var row: root.rows[cell.index] || ({})
            readonly property bool here: cell.row.id === root.current

            width: ListView.view.width
            height: 48
            radius: 8
            color: cell.here ? Theme.appTint("settings") : Theme.panel
            border { width: 2; color: cell.here ? Theme.appColor("settings") : Theme.border }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    root.current = cell.row.id
                    list.forceActiveFocus()
                    if (cell.row.value === undefined) root.activated(cell.row.id)
                }
            }
            Column {
                anchors { left: parent.left; leftMargin: 12; right: side.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
                spacing: 2
                Text {
                    width: parent.width
                    text: cell.row.title || ""
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 13; bold: true }
                }
                Text {
                    width: parent.width
                    visible: text !== ""
                    text: cell.row.hint || ""
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }
            Row {
                id: side
                anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                spacing: 4

                Rectangle {
                    visible: cell.row.percent !== undefined
                    anchors.verticalCenter: parent.verticalCenter
                    width: 120; height: 6; radius: 3
                    color: Theme.keycap
                    Rectangle {
                        width: parent.width * Math.max(0, Math.min(100, cell.row.percent || 0)) / 100
                        height: 6; radius: 3
                        color: Theme.appColor("settings")
                    }
                }
                Repeater {
                    model: cell.row.value !== undefined ? ["◀", "", "▶"] : []
                    Item {
                        id: part
                        required property string modelData
                        required property int index
                        width: part.index === 1 ? Math.max(90, label.implicitWidth) : 30
                        height: 40
                        Text {
                            id: label
                            anchors.centerIn: parent
                            text: part.index === 1 ? cell.row.value : part.modelData
                            textFormat: Text.PlainText
                            color: part.index === 1 ? Theme.text : Theme.muted
                            font { family: Theme.mono; pixelSize: 12; bold: part.index === 1 }
                        }
                        MouseArea {
                            anchors.fill: parent
                            enabled: part.index !== 1
                            onClicked: {
                                root.current = cell.row.id
                                list.forceActiveFocus()
                                root.changed(cell.row.id, part.index - 1)
                            }
                        }
                    }
                }
                Rectangle {
                    // KToggle changes itself when it is touched; here the setting decides.
                    visible: cell.row.on !== undefined
                    anchors.verticalCenter: parent.verticalCenter
                    width: 34; height: 18; radius: 9
                    color: cell.row.on ? Theme.appColor("settings") : Theme.keycap
                    border { width: cell.row.on ? 0 : 1; color: Theme.muted }
                    Rectangle {
                        y: 3
                        x: cell.row.on ? parent.width - width - 3 : 3
                        width: 12; height: 12; radius: 6
                        color: cell.row.on ? Theme.ink : Theme.muted
                    }
                }
                Text {
                    visible: !!cell.row.tag
                    anchors.verticalCenter: parent.verticalCenter
                    rightPadding: 6
                    text: cell.row.tag || ""
                    color: Theme.ok
                    font { family: Theme.mono; pixelSize: 11; bold: true }
                }
            }
        }
    }
}
