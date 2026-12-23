import QtQuick
import Konsolos.System
import Konsolos.Common
import "Format.js" as Fmt

// Root of Konsolos.System; the shell calls openMenu/prevSection/nextSection/back.
FocusScope {
    id: root

    property bool active: false
    property int section: 0
    property int cardIndex: 0

    readonly property int sectionCount: 5
    property bool updatesOpen: false     // the updates page, over the power section

    signal terminalRequested(string command)
    signal lockRequested()
    signal assistantRequested()

    // What Katip looks at when it is opened here.
    readonly property var assistantTopic: {
        const unit = root.section === 2 ? servicesPage.selectedUnit : ""
        return unit.length > 0
            ? { "kind": "service", "subject": unit, "title": unit.replace(/\.service$/, ""), "screen": "System screen, service " + unit }
            : { "kind": "system", "subject": "", "title": qsTr("Sistem"), "screen": "System screen" }
    }
    signal screenOffRequested()

    readonly property var tabs: [
        { "title": qsTr("Genel") },
        { "title": qsTr("İşlemler") },
        { "title": qsTr("Servisler") },
        { "title": qsTr("Güç") },
        { "title": qsTr("Görünüm") }
    ]

    readonly property var hints: {
        var menuHint = { "key": "START", "label": qsTr("Menü"), "trailing": true }
        var swapHint = { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
        if (root.section === 0) {
            return [
                { "key": "◀▶", "label": qsTr("Kart") },
                { "key": "A", "label": qsTr("Ayrıntı") },
                menuHint, swapHint
            ]
        }
        if (root.section === 1) {
            return [
                { "key": "▲▼", "label": qsTr("Seç") },
                { "key": "A", "label": qsTr("Eylemler") },
                { "key": "X", "label": qsTr("Sırala") },
                { "key": "/", "label": qsTr("Süz") },
                menuHint, swapHint
            ]
        }
        if (root.section === 3 && root.updatesOpen)
            return updatePage.hints
        if (root.section === 3 || root.section === 4) {
            return [
                { "key": "✛", "label": qsTr("Seç") },
                { "key": "A", "label": qsTr("Uygula") },
                menuHint, swapHint
            ]
        }
        return [
            { "key": "A", "label": qsTr("Başlat/durdur") },
            { "key": "X", "label": qsTr("Açılışta") },
            { "key": "Y", "label": qsTr("Günlük") },
            { "key": "L/R", "label": qsTr("Bölüm") },
            menuHint, swapHint
        ]
    }

    property string statusText: {
        if (root.section === 1)
            return qsTr("%1 işlem").arg(processes.count)
        if (root.section === 2 || root.section === 3)
            return qsTr("%1 servis").arg(services.count)
        return qsTr("%%1 CPU").arg(Fmt.num(stats.cpuTotal, 0))
    }

    SystemStats {
        id: stats
        active: root.active
    }

    ProcessModel {
        id: processes
        active: root.active
    }

    ServiceModel {
        id: services
        active: root.active
    }

    PowerControl {
        id: power
    }

    UpdateList {
        id: updates
    }

    Connections {
        target: PackageJob
        function onFinished() {
            stats.pollUpdates()
            updates.refresh()
        }
    }

    onActiveChanged: {
        if (root.active) {
            power.refresh()
            root.restoreFocus()
        }
    }

    function restoreFocus() {
        if (root.section === 1)
            processPage.focusList()
        else if (root.section === 2)
            servicesPage.focusList()
        else if (root.section === 3 && root.updatesOpen)
            updatePage.focusList()
        else if (root.section === 3)
            servicesPage.focusPower()
        else if (root.section === 4)
            themePage.focusList()
        else
            root.forceActiveFocus()
    }

    function setSection(index) {
        var next = ((index % root.sectionCount) + root.sectionCount) % root.sectionCount
        if (next === root.section)
            return
        if (menu.opened)
            menu.close()
        root.section = next
        root.updatesOpen = false
        root.cardIndex = 0
        root.restoreFocus()
    }

    function moveCard(delta) {
        var count = 6
        root.cardIndex = ((root.cardIndex + delta) % count + count) % count
    }

    function openMenu() {
        menu.model = root.menuModel()
        menu.open()
    }

    function prevSection() {
        root.setSection(root.section - 1)
    }

    function nextSection() {
        root.setSection(root.section + 1)
    }

    function back() {
        if (menu.opened) {
            menu.close()
            return true
        }
        if (root.section === 1)
            return processPage.back()
        if (root.section === 3 && root.updatesOpen)
            return updatePage.back()
        if (root.section === 2 || root.section === 3)
            return servicesPage.back()
        return false
    }

    function menuModel() {
        var items = [ { "label": qsTr("Kâtip'e sor"), "icon": "pen", "action": "assistant" },
                      { "label": qsTr("Yenile"), "icon": "↻", "action": "refresh" } ]
        if (root.section !== 1)
            return items
        var sorts = [
            ["cpu", qsTr("CPU")],
            ["memory", qsTr("Bellek")],
            ["pid", qsTr("PID")],
            ["name", qsTr("Ad")]
        ]
        for (var i = 0; i < sorts.length; ++i) {
            items.push({
                "label": qsTr("Sırala: %1").arg(sorts[i][1]),
                "icon": processes.sortKey === sorts[i][0] ? "•" : "",
                "action": "sort:" + sorts[i][0]
            })
        }
        return items
    }

    function runMenuAction(index) {
        var items = menu.model
        if (!items || index < 0 || index >= items.length)
            return
        var item = items[index]
        var action = item && item.action !== undefined ? String(item.action) : ""
        menu.close()
        if (action === "assistant") {
            root.assistantRequested()
        } else if (action === "refresh") {
            if (root.section === 1)
                processes.refresh()
            else if (root.section === 2 || root.section === 3)
                services.refresh()
        } else if (action.indexOf("sort:") === 0) {
            processes.sortKey = action.substring(5)
        }
    }

    function handleKey(event) {
        if (event.key === Qt.Key_Escape) {
            if (root.back())
                event.accepted = true
            return
        }
        if (root.section === 0) {
            if (event.key === Qt.Key_Left) {
                root.moveCard(-1)
                event.accepted = true
            } else if (event.key === Qt.Key_Right) {
                root.moveCard(1)
                event.accepted = true
            } else if (event.key === Qt.Key_Up) {
                root.moveCard(-3)
                event.accepted = true
            } else if (event.key === Qt.Key_Down) {
                root.moveCard(3)
                event.accepted = true
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                event.accepted = true
            }
            return
        }
        if (root.section !== 1)
            return
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (processPage.listHasFocus)
                processPage.activateCurrent()
            else
                processPage.focusList()
            event.accepted = true
        } else if (event.key === Qt.Key_X) {
            processPage.cycleSort()
            event.accepted = true
        } else if (event.key === Qt.Key_Slash) {
            processPage.openFilter()
            event.accepted = true
        } else if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
            if (!processPage.listHasFocus) {
                processPage.focusList()
                event.accepted = true
            }
        }
    }

    Keys.onPressed: (event) => root.handleKey(event)

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "system"
        title: qsTr("Sistem")
        icon: "activity"
        tabs: root.tabs
        currentTab: root.section
        onTabClicked: (index) => root.setSection(index)

        trailing: Text {
            // Only the number: five tabs leave no room for the word.
            visible: root.section === 1
            text: processes.count
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    Item {
        id: body
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }

        GeneralPage {
            anchors.fill: parent
            visible: root.section === 0
            stats: stats
            cardIndex: root.cardIndex
        }

        ProcessPage {
            id: processPage
            anchors.fill: parent
            visible: root.section === 1
            shown: root.section === 1 && root.active
            model: processes
            onMessage: (text, severity) => toast.show(text, severity)
            onTerminalRequested: (command) => root.terminalRequested(command)
        }

        ServicesPage {
            id: servicesPage
            anchors.fill: parent
            visible: root.section === 2 || (root.section === 3 && !root.updatesOpen)
            shown: visible && root.active
            model: services
            stats: stats
            power: power
            powerMode: root.section === 3
            onMessage: (text, severity) => toast.show(text, severity)
            onTerminalRequested: (command) => root.terminalRequested(command)
            onLockRequested: root.lockRequested()
            onScreenOffRequested: root.screenOffRequested()
            onUpdatesRequested: {
                root.updatesOpen = true
                root.restoreFocus()
            }
        }

        UpdatePage {
            id: updatePage
            anchors.fill: parent
            visible: root.section === 3 && root.updatesOpen
            shown: visible && root.active
            updates: updates
            onCloseRequested: {
                root.updatesOpen = false
                root.restoreFocus()
            }
        }

        ThemePage {
            id: themePage
            anchors.fill: parent
            visible: root.section === 4
            shown: root.section === 4 && root.active
            onMessage: (text, severity) => toast.show(text, severity)
        }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
        exits: root.section !== 1 || (!processPage.filterOpen && processPage.actionIndex < 0)
    }

    KToast {
        id: toast
        z: 10
        anchors { horizontalCenter: parent.horizontalCenter; bottom: hintBar.top; bottomMargin: 8 }
    }

    KActionSheet {
        id: menu
        z: 20
        anchors.fill: parent
        kind: "system"
        title: qsTr("Sistem")
        onTriggered: (index) => root.runMenuAction(index)
        onClosed: root.restoreFocus()
    }

    Connections {
        target: processes
        function onLastErrorChanged() {
            if (processes.lastError.length > 0)
                toast.show(processes.lastError, "error")
        }
    }

    Connections {
        target: services
        function onMessage(text, error) { toast.show(text, error ? "error" : "ok") }
    }

    Connections {
        target: power
        function onMessage(text, error) { toast.show(text, error ? "error" : "ok") }
    }
}
