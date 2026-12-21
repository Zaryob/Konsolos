import QtQuick
import Konsolos.System
import Konsolos.Common

// Servisler ve güç: solda servis listesi, sağda güncellemeler ve güç düğmeleri.
FocusScope {
    id: root

    required property var model
    required property var stats
    required property var power

    property bool shown: false

    readonly property color appColor: Theme.appColor("system")
    readonly property int rightWidth: 240

    signal message(string text, string severity)
    signal terminalRequested(string command)
    signal lockRequested()
    signal screenOffRequested()

    property int focusZone: 0          // 0 liste, 1 sağ sütun
    property int rightIndex: 0         // 0 güncelle, 1..4 güç ızgarası
    property int confirmStopRow: -1
    property int confirmPowerIndex: -1
    property string confirmPowerText: ""
    property string selectedUnit: ""
    property bool restoring: false

    readonly property bool listHasFocus: root.focusZone === 0

    readonly property var powerItems: [
        { "label": qsTr("Ekranı kapat"), "icon": "eye", "tint": "plain" },
        { "label": qsTr("Kilitle"), "icon": "lock", "tint": "plain" },
        { "label": qsTr("Yeniden başlat"), "icon": "refresh", "tint": "warn" },
        { "label": qsTr("Kapat"), "icon": "power", "tint": "danger" }
    ]

    function stateColor(kind) {
        if (kind === "running") return Theme.ok
        if (kind === "waiting") return Theme.blue
        if (kind === "failed") return Theme.danger
        return Theme.muted
    }

    function pendingText() {
        if (!root.stats) return ""
        const total = root.stats.pendingUpdates
        if (total < 0) return qsTr("bilinmiyor")
        return total > 0 ? qsTr("%1 paket").arg(total) : qsTr("güncel")
    }

    function packagesText() {
        if (!root.stats) return ""
        const raw = root.stats.pendingPackages
        if (!raw || raw.length === undefined || raw.length === 0) return ""
        var items = []
        for (var i = 0; i < raw.length; ++i)
            items.push(String(raw[i]))
        return items.join(", ")
    }

    function lastCheckText() {
        return root.stats ? String(root.stats.lastCheckText) : ""
    }

    function currentInfo() {
        if (!root.model) return null
        return root.model.unitAt(list.currentIndex)
    }

    function syncSelection() {
        if (root.restoring) return
        if (list.currentIndex < 0 || list.currentIndex >= list.count) return
        const info = root.model ? root.model.unitAt(list.currentIndex) : null
        root.selectedUnit = info && info.unit ? String(info.unit) : ""
    }

    function restoreSelection() {
        if (!root.model) return
        const total = list.count
        if (total <= 0) {
            root.selectedUnit = ""
            return
        }
        var index = root.selectedUnit.length > 0
                ? root.model.indexOfUnit(root.selectedUnit) : -1
        root.restoring = true
        if (index >= 0)
            list.currentIndex = index
        else
            list.currentIndex = Math.max(0, Math.min(list.currentIndex, total - 1))
        root.restoring = false
        root.syncSelection()
    }

    function focusList() {
        root.focusZone = 0
        root.forceActiveFocus()
        if (list.count > 0)
            list.currentIndex = Math.max(0, Math.min(list.currentIndex, list.count - 1))
        root.syncSelection()
        list.positionViewAtIndex(list.currentIndex, ListView.Contain)
    }

    function focusPower() {
        root.focusZone = 1
        root.rightIndex = 1
        root.forceActiveFocus()
    }

    function focusUpdates() {
        root.focusZone = 1
        root.rightIndex = 0
        root.forceActiveFocus()
    }

    function moveList(delta) {
        if (list.count <= 0) return
        const total = list.count
        list.currentIndex = ((list.currentIndex + delta) % total + total) % total
        root.syncSelection()
    }

    function toggleEnabled() {
        const info = root.currentInfo()
        if (!info || !info.unit) return
        root.model.setEnabled(list.currentIndex, !info.enabled)
    }

    function openJournal() {
        const info = root.currentInfo()
        if (!info || !info.unit) return
        const cmd = root.model.journalCommand(list.currentIndex)
        if (cmd && cmd.length > 0)
            root.terminalRequested(cmd)
    }

    function activateRow() {
        const info = root.currentInfo()
        if (!info || !info.unit) return
        const kind = String(info.stateKind)
        if (kind === "busy") {
            root.message(qsTr("İşlem sürüyor"), "info")
            return
        }
        if (kind === "running" || kind === "waiting") {
            if (root.confirmStopRow === list.currentIndex) {
                root.confirmStopRow = -1
                root.model.startStop(list.currentIndex)
            } else {
                root.confirmStopRow = list.currentIndex
            }
            return
        }
        root.model.startStop(list.currentIndex)
    }

    function moveRight(dx, dy) {
        if (root.rightIndex === 0) {
            if (dx < 0) {
                root.focusZone = 0
                root.focusList()
            } else if (dy > 0) {
                root.rightIndex = 1
            }
            return
        }
        const cell = root.rightIndex - 1
        const col = cell % 2
        const row = Math.floor(cell / 2)
        if (dx < 0) {
            if (col === 0) {
                root.focusZone = 0
                root.focusList()
            } else {
                root.rightIndex = root.rightIndex - 1
            }
        } else if (dx > 0) {
            if (col === 0)
                root.rightIndex = root.rightIndex + 1
        } else if (dy < 0) {
            if (row === 0)
                root.rightIndex = 0
        } else if (dy > 0) {
            if (row === 0)
                root.rightIndex = root.rightIndex + 2
        }
    }

    function activateRight() {
        if (root.rightIndex === 0) {
            root.terminalRequested("sudo apt full-upgrade")
            return
        }
        const powerIndex = root.rightIndex
        if (powerIndex === 1) {
            root.screenOffRequested()
            return
        }
        if (powerIndex === 2) {
            root.lockRequested()
            return
        }
        root.confirmPowerIndex = powerIndex
        root.confirmPowerText = powerIndex === 3
                ? qsTr("Yeniden başlat? A: evet · B: hayır")
                : qsTr("Kapat? A: evet · B: hayır")
    }

    function commitPower(index) {
        root.confirmPowerIndex = -1
        if (index === 3) {
            if (root.power && root.power.canReboot)
                root.power.reboot()
            else
                root.message(qsTr("Yeniden başlatma kullanılamıyor"), "error")
        } else if (index === 4) {
            if (root.power && root.power.canPowerOff)
                root.power.powerOff()
            else
                root.message(qsTr("Kapatma kullanılamıyor"), "error")
        }
    }

    function back() {
        if (root.confirmPowerIndex >= 0) {
            root.confirmPowerIndex = -1
            return true
        }
        if (root.confirmStopRow >= 0) {
            root.confirmStopRow = -1
            return true
        }
        if (root.focusZone === 1) {
            root.focusZone = 0
            root.focusList()
            return true
        }
        return false
    }

    function handleKey(event) {
        if (root.confirmPowerIndex >= 0) {
            if (event.key === Qt.Key_A || event.key === Qt.Key_Return
                    || event.key === Qt.Key_Enter) {
                root.commitPower(root.confirmPowerIndex)
            } else if (event.key === Qt.Key_B || event.key === Qt.Key_Escape) {
                root.confirmPowerIndex = -1
            }
            event.accepted = true
            return
        }

        if (root.confirmStopRow >= 0) {
            if (event.key === Qt.Key_A || event.key === Qt.Key_Return
                    || event.key === Qt.Key_Enter) {
                const row = root.confirmStopRow
                root.confirmStopRow = -1
                if (root.model)
                    root.model.startStop(row)
            } else {
                root.confirmStopRow = -1
            }
            event.accepted = true
            return
        }

        if (root.focusZone === 1) {
            if (event.key === Qt.Key_Left) {
                root.moveRight(-1, 0)
                event.accepted = true
            } else if (event.key === Qt.Key_Right) {
                root.moveRight(1, 0)
                event.accepted = true
            } else if (event.key === Qt.Key_Up) {
                root.moveRight(0, -1)
                event.accepted = true
            } else if (event.key === Qt.Key_Down) {
                root.moveRight(0, 1)
                event.accepted = true
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                       || event.key === Qt.Key_A) {
                root.activateRight()
                event.accepted = true
            }
            return
        }

        if (event.key === Qt.Key_Up) {
            root.moveList(-1)
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            root.moveList(1)
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            root.focusZone = 1
            root.rightIndex = 1
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                   || event.key === Qt.Key_A) {
            root.activateRow()
            event.accepted = true
        } else if (event.key === Qt.Key_X) {
            root.toggleEnabled()
            event.accepted = true
        } else if (event.key === Qt.Key_Y) {
            root.openJournal()
            event.accepted = true
        }
    }

    function powerTint(tint) {
        if (tint === "warn") return "#241D0E"
        if (tint === "danger") return Theme.dangerTint
        return Theme.panel
    }

    function powerBorder(tint) {
        if (tint === "warn") return "#4A3A16"
        if (tint === "danger") return "#5A2A26"
        return Theme.border
    }

    function powerAccent(tint) {
        if (tint === "warn") return Theme.accent
        if (tint === "danger") return Theme.danger
        return Theme.text
    }

    onShownChanged: {
        if (root.shown)
            root.forceActiveFocus()
    }

    Keys.onPressed: (event) => root.handleKey(event)

    Connections {
        target: root.model
        ignoreUnknownSignals: true
        function onCountChanged() { Qt.callLater(root.restoreSelection) }
        function onModelReset() { Qt.callLater(root.restoreSelection) }
        function onDataChanged() { Qt.callLater(root.restoreSelection) }
    }

    Row {
        anchors.fill: parent
        spacing: 0

        Item {
            id: leftPane
            width: parent.width - root.rightWidth
            height: parent.height

            Column {
                anchors {
                    fill: parent
                    leftMargin: 8
                    rightMargin: 8
                    topMargin: 6
                    bottomMargin: 6
                }
                spacing: 2

                Row {
                    width: parent.width
                    height: 16

                    Text {
                        width: parent.width - 110
                        text: qsTr("SERVİS")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
                    }

                    Text {
                        width: 110
                        horizontalAlignment: Text.AlignRight
                        text: qsTr("DURUM · AÇILIŞTA")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
                    }
                }

                ListView {
                    id: list
                    width: parent.width
                    height: parent.height - 18
                    clip: true
                    interactive: true
                    keyNavigationEnabled: false
                    activeFocusOnTab: false
                    boundsBehavior: Flickable.StopAtBounds
                    spacing: 2
                    model: root.model
                    currentIndex: 0

                    onCurrentIndexChanged: root.syncSelection()

                    delegate: Rectangle {
                        id: rowItem

                        required property int index
                        required property string name
                        required property string description
                        required property string state
                        required property string stateKind
                        required property bool enabled
                        required property string unit

                        readonly property bool selected: ListView.isCurrentItem
                        readonly property bool confirming: root.confirmStopRow === rowItem.index

                        width: list.width
                        height: 40
                        radius: 8
                        color: rowItem.selected ? Theme.appTint("system") : "transparent"
                        border.width: 2
                        border.color: rowItem.selected ? root.appColor : "transparent"

                        Row {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 9

                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
                                anchors.verticalCenter: parent.verticalCenter
                                color: root.stateColor(String(rowItem.stateKind))
                            }

                            Column {
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - 8 - 9 - 74 - 9 - 30 - 9
                                spacing: 1

                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: rowItem.name
                                    color: Theme.text
                                    font { family: Theme.mono; pixelSize: 12; bold: true }
                                }

                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: rowItem.confirming
                                          ? qsTr("Durdurmak için tekrar A")
                                          : rowItem.description
                                    color: rowItem.confirming ? Theme.accent : Theme.muted
                                    font { family: Theme.mono; pixelSize: 10 }
                                }
                            }

                            Text {
                                width: 74
                                anchors.verticalCenter: parent.verticalCenter
                                horizontalAlignment: Text.AlignRight
                                elide: Text.ElideRight
                                text: rowItem.state
                                color: root.stateColor(String(rowItem.stateKind))
                                font { family: Theme.mono; pixelSize: 11 }
                            }

                            KToggle {
                                anchors.verticalCenter: parent.verticalCenter
                                kind: "system"
                                checked: rowItem.enabled
                                onToggled: (checked) => {
                                    if (root.model)
                                        root.model.setEnabled(rowItem.index, checked)
                                }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                list.currentIndex = rowItem.index
                                root.focusZone = 0
                                root.forceActiveFocus()
                            }
                            onDoubleClicked: {
                                list.currentIndex = rowItem.index
                                root.activateRow()
                            }
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: list.count === 0
                text: qsTr("servis yok")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 12 }
            }
        }

        Rectangle {
            id: rightPanel
            width: root.rightWidth
            height: parent.height
            color: Theme.bar

            Rectangle {
                anchors {
                    left: parent.left
                    top: parent.top
                    bottom: parent.bottom
                }
                width: 1
                color: Theme.divider
            }

            Column {
                anchors {
                    left: parent.left
                    right: parent.right
                    top: parent.top
                    leftMargin: 9
                    rightMargin: 8
                    topMargin: 8
                }
                spacing: 8

                Rectangle {
                    id: updatesCard
                    width: parent.width
                    height: updatesColumn.implicitHeight + 16
                    radius: 9
                    color: Theme.panel
                    border.width: 1
                    border.color: Theme.border

                    Column {
                        id: updatesColumn
                        anchors {
                            left: parent.left
                            right: parent.right
                            top: parent.top
                            margins: 8
                        }
                        spacing: 6

                        Text {
                            text: qsTr("GÜNCELLEMELER")
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
                        }

                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: root.pendingText()
                            color: Theme.text
                            font { family: Theme.mono; pixelSize: 13; bold: true }
                        }

                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: {
                                const packages = root.packagesText()
                                const check = root.lastCheckText()
                                return packages.length > 0 ? packages + " · " + check : check
                            }
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 10 }
                        }

                        Rectangle {
                            id: updateButton
                            readonly property bool focused: root.focusZone === 1 && root.rightIndex === 0
                            width: parent.width
                            height: 34
                            radius: 7
                            color: root.appColor
                            border.width: updateButton.focused ? 2 : 0
                            border.color: Theme.text

                            Row {
                                anchors.centerIn: parent
                                spacing: 6

                                KIcon {
                                    name: "refresh"
                                    color: "#170F22"
                                    size: 13
                                    anchors.verticalCenter: parent.verticalCenter
                                }

                                Text {
                                    text: qsTr("Güncelle")
                                    color: "#170F22"
                                    font { family: Theme.mono; pixelSize: 12; bold: true }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    root.focusZone = 1
                                    root.rightIndex = 0
                                    root.activateRight()
                                }
                            }
                        }
                    }
                }

                Text {
                    text: qsTr("GÜÇ")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
                }

                Grid {
                    id: powerGrid
                    width: parent.width
                    columns: 2
                    columnSpacing: 6
                    rowSpacing: 6

                    readonly property real cellWidth: (width - columnSpacing) / 2

                    Repeater {
                        model: root.powerItems

                        delegate: Rectangle {
                            id: powerButton
                            required property int index
                            required property var modelData

                            readonly property string tint: modelData && modelData.tint
                                    ? String(modelData.tint) : "plain"
                            readonly property bool focused:
                                root.focusZone === 1 && root.rightIndex === (powerButton.index + 1)

                            width: powerGrid.cellWidth
                            height: 44
                            radius: 8
                            color: root.powerTint(powerButton.tint)
                            border.width: powerButton.focused ? 2 : 1
                            border.color: powerButton.focused
                                          ? root.powerAccent(powerButton.tint)
                                          : root.powerBorder(powerButton.tint)

                            Column {
                                anchors.centerIn: parent
                                spacing: 3

                                KIcon {
                                    name: powerButton.modelData.icon
                                    color: root.powerAccent(powerButton.tint)
                                    size: 15
                                    anchors.horizontalCenter: parent.horizontalCenter
                                }

                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: powerButton.modelData.label
                                    color: root.powerAccent(powerButton.tint)
                                    font { family: Theme.mono; pixelSize: 11 }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    root.focusZone = 1
                                    root.rightIndex = powerButton.index + 1
                                    root.activateRight()
                                }
                            }
                        }
                    }
                }

                Text {
                    width: parent.width
                    visible: root.confirmPowerIndex >= 0
                    wrapMode: Text.WordWrap
                    text: root.confirmPowerText
                    color: Theme.danger
                    font { family: Theme.mono; pixelSize: 10 }
                }
            }
        }
    }
}
