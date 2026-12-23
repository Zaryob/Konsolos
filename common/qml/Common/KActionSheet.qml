import QtQuick
import Konsolos.Common

// Bottom action sheet; place it over the page and call open().
FocusScope {
    id: root

    property string kind: "files"
    property string title
    property string subtitle
    property var model: []
    property int currentIndex: 0
    property bool opened: false

    signal triggered(int index)
    signal closed()

    readonly property color appColor: Theme.appColor(root.kind)
    readonly property color appTint: Theme.appTint(root.kind)

    visible: root.opened

    function open() {
        root.currentIndex = 0
        root.opened = true
        root.forceActiveFocus()
    }

    function close() {
        if (!root.opened)
            return
        root.opened = false
        root.closed()
    }

    function move(delta) {
        var items = root.model
        if (!items || items.length === undefined || items.length === 0)
            return
        var count = items.length
        var next = root.currentIndex
        for (var step = 0; step < count; ++step) {
            next += delta
            if (next < 0)
                next = count - 1
            if (next >= count)
                next = 0
            var item = items[next]
            if (!item || item.enabled !== false)
                break
        }
        root.currentIndex = next
    }

    function activate(index) {
        var items = root.model
        if (!items || index < 0 || index >= items.length)
            return
        var item = items[index]
        if (!item || item.enabled === false)
            return
        root.triggered(index)
    }

    onOpenedChanged: {
        if (root.opened)
            root.forceActiveFocus()
    }

    Keys.onUpPressed: (event) => {
        root.move(-1)
        event.accepted = true
    }
    Keys.onDownPressed: (event) => {
        root.move(1)
        event.accepted = true
    }
    Keys.onReturnPressed: (event) => {
        root.activate(root.currentIndex)
        event.accepted = true
    }
    Keys.onEnterPressed: (event) => {
        root.activate(root.currentIndex)
        event.accepted = true
    }
    Keys.onEscapePressed: (event) => {
        root.close()
        event.accepted = true
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.close()
    }

    Rectangle {
        id: sheet
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: layout.implicitHeight + 20
        color: Theme.sheetBg

        Rectangle {
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: 2
            color: root.appColor
        }

        MouseArea {
            anchors.fill: parent
        }

        Column {
            id: layout
            anchors { left: parent.left; right: parent.right; top: parent.top
                leftMargin: 10; rightMargin: 10; topMargin: 10 }
            spacing: 6

            Row {
                width: parent.width
                spacing: 8

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.title
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 12; bold: true }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.subtitle.length > 0
                    text: root.subtitle
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }

            // A long menu scrolls; the sheet never grows past the top of the page.
            KRowFlick {
                width: parent.width
                height: Math.min(rowColumn.implicitHeight, root.height - 56)
                tail: 0
                column: rowColumn
                rows: rowRepeater
                current: root.currentIndex

                Column {
                    id: rowColumn
                    width: parent.width
                    spacing: 6

                    Repeater {
                        id: rowRepeater
                        model: root.model
                        delegate: Rectangle {
                            id: row

                            required property int index
                            required property var modelData

                            readonly property bool active: index === root.currentIndex
                            readonly property bool danger: modelData && modelData.danger === true
                            readonly property bool enabledItem: !modelData || modelData.enabled !== false
                            readonly property string rowIcon: modelData && modelData.icon !== undefined ? String(modelData.icon) : ""
                            readonly property string rowLabel: modelData && modelData.label !== undefined ? String(modelData.label) : ""

                            width: rowColumn.width
                            height: 44
                            radius: 8
                            color: row.active ? (row.danger ? Theme.dangerTint : root.appTint) : Theme.panel
                            border.width: 2
                            border.color: row.active ? (row.danger ? Theme.danger : root.appColor) : Theme.border
                            opacity: row.enabledItem ? 1 : 0.45

                            Row {
                                anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                                spacing: 8

                                // Known names are drawn as line icons, anything else as text.
                                KIcon {
                                    id: lineIcon
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: available
                                    name: row.rowIcon
                                    size: 18
                                    color: row.danger ? Theme.danger : (row.active ? root.appColor : Theme.textSoft)
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: row.rowIcon.length > 0 && !lineIcon.available
                                    text: row.rowIcon
                                    color: row.danger ? Theme.danger : (row.active ? root.appColor : Theme.textSoft)
                                    font { family: Theme.mono; pixelSize: 14 }
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: row.rowLabel
                                    color: row.danger ? Theme.danger : Theme.text
                                    font { family: Theme.mono; pixelSize: 12 }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    if (!row.enabledItem)
                                        return
                                    root.currentIndex = row.index
                                    root.activate(row.index)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
