import QtQuick
import Konsolos.System
import Konsolos.Common
import "Format.js" as Fmt

// Processes: a list that can be sorted and filtered, and an actions box.
Item {
    id: root

    required property var model
    property bool shown: false
    property bool filterOpen: false

    property int actionIndex: -1
    property int actionButton: 0
    property int actionPid: -1
    property string actionLabel: ""
    property bool actionOwn: false

    // The selected process is tracked by pid, so the highlight stays when the model is sorted again.
    property int selectedPid: -1
    property bool restoringSelection: false

    readonly property color appColor: Theme.appColor("system")
    readonly property string sortKey: root.model ? String(root.model.sortKey) : ""
    readonly property bool listHasFocus: list.activeFocus

    readonly property int pidWidth: 56
    readonly property int userWidth: 60
    readonly property int cpuWidth: 56
    readonly property int memoryWidth: 70
    readonly property int cellSpacing: 6
    readonly property int cellPadding: 8
    readonly property real nameWidth: Math.max(60, width - 32 - pidWidth - userWidth
                                                  - cpuWidth - memoryWidth - 4 * cellSpacing)

    readonly property var actionItems: [
        { "label": qsTr("Durdur (TERM)"), "action": "term", "danger": false },
        { "label": qsTr("Öldür (KILL)"), "action": "kill", "danger": true },
        { "label": qsTr("Öncelik (nice)"), "action": "nice", "danger": false },
        { "label": qsTr("Terminalde izle"), "action": "watch", "danger": false }
    ]

    signal message(string text, string severity)
    signal terminalRequested(string command)

    onShownChanged: {
        if (root.shown)
            root.focusList()
    }

    function focusList() {
        if (root.shown)
            list.forceActiveFocus()
    }

    function currentPid() {
        var item = list.currentItem
        if (item && item.pid !== undefined)
            return item.pid
        return -1
    }

    // Keeps the highlight on the selected pid after the model has changed.
    function restoreSelection() {
        if (!root.model)
            return
        var total = list.count
        if (total <= 0) {
            root.selectedPid = -1
            return
        }
        var index = root.selectedPid >= 0 ? root.model.indexOfPid(root.selectedPid) : -1
        root.restoringSelection = true
        if (index >= 0)
            list.currentIndex = index
        else
            list.currentIndex = Math.max(0, Math.min(list.currentIndex, total - 1))
        root.restoringSelection = false
        root.selectedPid = root.currentPid()
    }

    function openFilter() {
        if (root.actionIndex >= 0)
            return
        root.filterOpen = true
        filterField.input.forceActiveFocus()
    }

    function closeFilter() {
        filterField.text = ""
        if (root.model)
            root.model.filter = ""
        root.filterOpen = false
        root.focusList()
    }

    function cycleSort() {
        if (root.actionIndex >= 0 || !root.model)
            return
        root.model.cycleSort()
    }

    function activateCurrent() {
        if (!root.model || root.model.count === 0 || root.actionIndex >= 0)
            return
        var item = list.currentItem
        if (!item) {
            list.currentIndex = 0
            item = list.currentItem
        }
        if (!item)
            return
        root.selectedPid = item.pid
        root.actionPid = item.pid
        root.actionLabel = item.display.length > 0 ? item.display : item.name
        root.actionOwn = item.own
        root.actionButton = 0
        root.actionIndex = item.index
        actionBox.forceActiveFocus()
    }

    function closeAction() {
        if (root.actionIndex < 0)
            return
        root.actionIndex = -1
        root.focusList()
    }

    function back() {
        if (root.actionIndex >= 0) {
            root.closeAction()
            return true
        }
        if (root.filterOpen) {
            root.closeFilter()
            return true
        }
        return false
    }

    function moveAction(delta) {
        var count = root.actionItems.length
        root.actionButton = ((root.actionButton + delta) % count + count) % count
    }

    function runAction(action) {
        if (!root.model || !root.actionOwn)
            return
        var ok = true
        var info = ""
        if (action === "term") {
            ok = root.model.terminate(root.actionPid)
            info = qsTr("%1: TERM gönderildi").arg(root.actionPid)
        } else if (action === "kill") {
            ok = root.model.kill(root.actionPid)
            info = qsTr("%1: KILL gönderildi").arg(root.actionPid)
        } else if (action === "nice") {
            ok = root.model.renice(root.actionPid, 5)
            info = qsTr("%1: öncelik +5").arg(root.actionPid)
        } else if (action === "watch") {
            root.closeAction()
            root.terminalRequested("top -p " + root.actionPid)
            return
        } else {
            return
        }
        if (ok && info.length > 0)
            root.message(info, "ok")
        root.closeAction()
    }

    function handleActionKey(event) {
        if (event.key === Qt.Key_Escape) {
            root.closeAction()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Left) {
            root.moveAction(-1)
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            root.moveAction(1)
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            root.moveAction(-2)
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            root.moveAction(2)
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            var items = root.actionItems
            if (root.actionButton >= 0 && root.actionButton < items.length)
                root.runAction(items[root.actionButton].action)
            event.accepted = true
        }
    }

    Item {
        id: filterRow
        anchors { left: parent.left; right: parent.right; top: parent.top
            leftMargin: 8; rightMargin: 8; topMargin: 6 }
        visible: root.filterOpen
        height: visible ? filterField.implicitHeight : 0

        KField {
            id: filterField
            anchors { left: parent.left; right: parent.right; top: parent.top }
            kind: "system"
            label: qsTr("Süz")
            placeholder: qsTr("ad, kullanıcı ya da PID")
            onEdited: (text) => {
                if (root.model)
                    root.model.filter = text
            }
            onAccepted: root.focusList()
            Keys.onEscapePressed: (event) => {
                root.closeFilter()
                event.accepted = true
            }
        }
    }

    Row {
        id: headerRow
        anchors { left: parent.left; right: parent.right; top: filterRow.bottom
            leftMargin: 16; rightMargin: 16; topMargin: 4 }
        height: 16
        spacing: root.cellSpacing

        Text {
            width: root.pidWidth
            text: root.sortKey === "pid" ? qsTr("PID") + " ▾" : qsTr("PID")
            color: root.sortKey === "pid" ? root.appColor : Theme.muted
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }

        Text {
            width: root.nameWidth
            elide: Text.ElideRight
            text: root.sortKey === "name" ? qsTr("AD") + " ▾" : qsTr("AD")
            color: root.sortKey === "name" ? root.appColor : Theme.muted
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }

        Text {
            width: root.userWidth
            elide: Text.ElideRight
            text: qsTr("KULL.")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }

        Text {
            width: root.cpuWidth
            horizontalAlignment: Text.AlignRight
            text: root.sortKey === "cpu" ? qsTr("CPU") + " ▾" : qsTr("CPU")
            color: root.sortKey === "cpu" ? root.appColor : Theme.muted
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }

        Text {
            width: root.memoryWidth
            horizontalAlignment: Text.AlignRight
            text: root.sortKey === "memory" ? qsTr("BELLEK") + " ▾" : qsTr("BELLEK")
            color: root.sortKey === "memory" ? root.appColor : Theme.muted
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: headerRow.bottom; bottom: parent.bottom
            leftMargin: 8; rightMargin: 8; topMargin: 2; bottomMargin: 6 }
        clip: true
        interactive: true
        keyNavigationEnabled: true
        keyNavigationWraps: true
        boundsBehavior: Flickable.StopAtBounds
        spacing: 2
        model: root.model
        currentIndex: 0

        onCurrentIndexChanged: {
            if (root.restoringSelection)
                return
            var item = list.currentItem
            if (item && item.pid !== undefined)
                root.selectedPid = item.pid
        }

        delegate: Rectangle {
            id: rowItem

            required property int index
            required property int pid
            required property string name
            required property string display
            required property string user
            required property real cpu
            required property string memoryText
            required property bool own

            readonly property bool selected: ListView.isCurrentItem
            readonly property string label: display.length > 0 ? display : name

            width: list.width
            height: 40
            radius: 6
            color: rowItem.selected ? Theme.appTint("system") : "transparent"
            border.width: 2
            border.color: rowItem.selected ? root.appColor : "transparent"

            Row {
                id: cells
                anchors { fill: parent; leftMargin: root.cellPadding; rightMargin: root.cellPadding }
                spacing: root.cellSpacing

                Text {
                    height: cells.height
                    verticalAlignment: Text.AlignVCenter
                    width: root.pidWidth
                    text: String(rowItem.pid)
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 12 }
                }

                Text {
                    height: cells.height
                    verticalAlignment: Text.AlignVCenter
                    width: root.nameWidth
                    elide: Text.ElideRight
                    text: rowItem.label
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 12 }
                }

                Text {
                    height: cells.height
                    verticalAlignment: Text.AlignVCenter
                    width: root.userWidth
                    elide: Text.ElideRight
                    text: rowItem.user
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 12 }
                }

                Text {
                    height: cells.height
                    verticalAlignment: Text.AlignVCenter
                    width: root.cpuWidth
                    horizontalAlignment: Text.AlignRight
                    text: Fmt.num(rowItem.cpu, 1)
                    color: rowItem.cpu > 25 ? Theme.danger : Theme.text
                    font { family: Theme.mono; pixelSize: 12 }
                }

                Text {
                    height: cells.height
                    verticalAlignment: Text.AlignVCenter
                    width: root.memoryWidth
                    horizontalAlignment: Text.AlignRight
                    text: rowItem.memoryText
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 12 }
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    list.currentIndex = rowItem.index
                    root.selectedPid = rowItem.pid
                    list.forceActiveFocus()
                }
                onDoubleClicked: {
                    list.currentIndex = rowItem.index
                    root.selectedPid = rowItem.pid
                    root.activateCurrent()
                }
            }
        }
    }

    // Find the selected pid again when the model refreshes itself.
    Connections {
        target: root.model
        ignoreUnknownSignals: true

        function onCountChanged() { root.restoreSelection() }
        function onDataChanged() { root.restoreSelection() }
        function onModelReset() { root.restoreSelection() }
        function onRowsMoved() { root.restoreSelection() }
    }

    Text {
        anchors.centerIn: parent
        visible: list.count === 0
        text: root.filterOpen && root.model && root.model.filter.length > 0
              ? qsTr("eşleşen işlem yok")
              : qsTr("işlem yok")
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 12 }
    }

    Rectangle {
        id: actionBox
        visible: root.actionIndex >= 0
        focus: visible
        anchors { right: parent.right; bottom: parent.bottom; rightMargin: 12; bottomMargin: 10 }
        width: 300
        height: boxLayout.implicitHeight + 20
        radius: 10
        color: Theme.ink
        border.width: 2
        border.color: root.appColor

        Keys.onPressed: (event) => root.handleActionKey(event)

        Column {
            id: boxLayout
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
            spacing: 8

            Text {
                width: parent.width
                elide: Text.ElideRight
                text: root.actionPid + " · " + root.actionLabel
                color: Theme.text
                font { family: Theme.mono; pixelSize: 12; bold: true }
            }

            Grid {
                id: actionGrid
                width: parent.width
                columns: 2
                columnSpacing: 6
                rowSpacing: 6

                readonly property real cellWidth: (width - columnSpacing) / 2

                Repeater {
                    model: root.actionItems

                    delegate: Rectangle {
                        id: actionButton

                        required property int index
                        required property var modelData

                        readonly property bool current: index === root.actionButton
                        readonly property bool danger: modelData && modelData.danger === true
                        readonly property string label:
                            modelData && modelData.label !== undefined ? String(modelData.label) : ""

                        width: actionGrid.cellWidth
                        height: 36
                        radius: 7
                        color: actionButton.danger ? Theme.dangerTint
                                                   : (actionButton.current ? Theme.appTint("system") : Theme.panel)
                        border.width: actionButton.current ? 2 : 1
                        border.color: actionButton.danger ? Theme.danger
                                                          : (actionButton.current ? root.appColor : Theme.border)
                        opacity: root.actionOwn ? 1 : 0.45

                        Text {
                            anchors.centerIn: parent
                            text: actionButton.label
                            color: actionButton.danger ? Theme.danger : Theme.text
                            font { family: Theme.mono; pixelSize: 12 }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (!root.actionOwn)
                                    return
                                root.actionButton = actionButton.index
                                root.runAction(actionButton.modelData.action)
                            }
                        }
                    }
                }
            }

            Text {
                width: parent.width
                visible: !root.actionOwn
                wrapMode: Text.WordWrap
                text: qsTr("Başka kullanıcının işlemi: eylemler kapalı")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10 }
            }
        }
    }
}
