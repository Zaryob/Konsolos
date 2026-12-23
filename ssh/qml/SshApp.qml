import QtQuick
import Konsolos.Ssh
import Konsolos.Common

// Root of Konsolos.Ssh; the shell calls openMenu/prevSection/nextSection/back.
FocusScope {
    id: root

    property bool active: false
    property bool searchOpen: false

    readonly property bool formOpen: form.opened
    readonly property var detail: list.detail

    property string pendingAlias: ""
    property bool pendingNewTab: false
    property bool checking: false

    signal sshRequested(string alias, bool newTab)
    signal terminalRequested(string command)
    signal assistantRequested()

    // What Katip looks at when it is opened here: the selected server.
    readonly property var assistantTopic: {
        const alias = root.detail && root.detail.alias ? String(root.detail.alias) : ""
        return alias.length > 0 && !root.formOpen && !hostKeyDialog.visible
            ? { "kind": "ssh", "subject": alias, "title": alias, "screen": "SSH screen, server " + alias } : null
    }

    readonly property var hints: {
        if (hostKeyDialog.visible) {
            if (hostKeyDialog.isChanged)
                return [{ "key": "Esc", "label": qsTr("Kapat") }]
            return [
                { "key": "◀▶", "label": qsTr("Seç") },
                { "key": "Enter", "label": qsTr("Onayla") },
                { "key": "Esc", "label": qsTr("Vazgeç") }
            ]
        }
        var menuHint = { "key": "START", "label": qsTr("Menü"), "trailing": true }
        var swapHint = { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
        if (root.formOpen) {
            return [
                { "key": "Tab", "label": qsTr("Alan") },
                { "key": "Enter", "label": qsTr("Sonraki") },
                { "key": "Esc", "label": qsTr("Vazgeç") },
                { "key": "START", "label": qsTr("Kaydet"), "trailing": true }
            ]
        }
        return [
            { "key": "A", "label": qsTr("Bağlan") },
            { "key": "Y", "label": qsTr("Yeni sekmede") },
            { "key": "X", "label": qsTr("Düzenle") },
            { "key": "L/R", "label": qsTr("Grup") },
            menuHint, swapHint
        ]
    }

    property string statusText: qsTr("%n sunucu", "", servers.count)

    onActiveChanged: {
        servers.active = root.active
        if (root.active && !root.formOpen && !root.searchOpen && !hostKeyDialog.visible)
            root.forceActiveFocus()
    }

    onFormOpenChanged: {
        if (!root.formOpen && root.active && !hostKeyDialog.visible)
            root.forceActiveFocus()
    }

    ServerListModel {
        id: servers
    }

    SshTools {
        id: tools
    }

    HostKeyCheck {
        id: hostKeyCheck
    }

    Component.onCompleted: {
        servers.active = root.active
        if (root.active)
            root.forceActiveFocus()
    }

    function restoreFocus() {
        // Take focus back only while this section is active; do not steal it from the terminal.
        if (!root.active)
            return
        if (hostKeyDialog.visible)
            return
        if (root.searchOpen) {
            searchInput.forceActiveFocus()
            return
        }
        root.forceActiveFocus()
    }

    function openSearch() {
        root.searchOpen = true
        searchInput.text = servers.search
        searchInput.forceActiveFocus()
    }

    function closeSearch() {
        if (!root.searchOpen)
            return false
        root.searchOpen = false
        servers.search = ""
        searchInput.text = ""
        root.forceActiveFocus()
        return true
    }

    function refresh() {
        if (servers.active) {
            servers.active = false
            servers.active = true
        }
        list.clampSelection()
    }

    function stepGroup(delta) {
        const groups = servers.groups
        if (!groups || groups.length === 0)
            return
        var index = 0
        if (servers.group.length > 0) {
            for (var i = 1; i < groups.length; ++i) {
                if (String(groups[i].name) === servers.group) {
                    index = i
                    break
                }
            }
        }
        const next = ((index + delta) % groups.length + groups.length) % groups.length
        servers.group = next === 0 ? "" : String(groups[next].name)
        list.clampSelection()
    }

    function moveSelection(delta) {
        const count = servers.count
        if (count === 0)
            return
        var next = list.currentIndex + delta
        if (next < 0)
            next = count - 1
        if (next >= count)
            next = 0
        list.currentIndex = next
    }

    function openForm(alias) {
        const name = alias === undefined ? "" : String(alias)
        const row = name.length > 0 ? servers.indexOfAlias(name) : -1
        const data = row >= 0 ? servers.get(row) : ({})
        form.editAlias = name
        form.readOnly = data.readOnly === true
        form.load(data)
        form.opened = true
        if (form.readOnly)
            toast.show(qsTr("~/.ssh/config içinde elle yazılmış; burada değiştirilemez"), "info")
    }

    function requestConnect(alias) {
        if (!alias || alias.length === 0)
            return
        servers.touch(alias)
        // Take the page's focus back before the terminal is shown.
        root.restoreFocus()
        root.sshRequested(alias, root.pendingNewTab)
        root.pendingAlias = ""
        root.pendingNewTab = false
    }

    function connectTo(alias, newTab) {
        if (!alias || alias.length === 0)
            return
        if (root.checking || hostKeyDialog.visible)
            return
        root.pendingAlias = String(alias)
        root.pendingNewTab = newTab === true
        root.checking = true
        toast.show(qsTr("Sunucu kimliği denetleniyor…"), "info")
        hostKeyCheck.check(root.pendingAlias)
    }

    function cancelCheck() {
        if (root.pendingAlias.length > 0)
            hostKeyCheck.cancel(root.pendingAlias)
        root.pendingAlias = ""
        root.pendingNewTab = false
        root.checking = false
        if (hostKeyDialog.visible)
            hostKeyDialog.close()
        root.restoreFocus()
    }

    function connectCurrent(newTab) {
        const alias = root.detail && root.detail.alias !== undefined ? String(root.detail.alias) : ""
        if (alias.length === 0)
            return
        root.connectTo(alias, newTab)
    }

    function editCurrent() {
        const alias = root.detail && root.detail.alias !== undefined ? String(root.detail.alias) : ""
        root.openForm(alias)
    }

    function testCurrent() {
        if (!root.detail || root.detail.alias === undefined)
            return
        tools.test(String(root.detail.alias))
    }

    function removeCurrent() {
        if (!root.detail || root.detail.alias === undefined)
            return
        const alias = String(root.detail.alias)
        if (servers.remove(alias))
            toast.show(qsTr("%1 silindi").arg(alias), "ok")
    }

    function menuModel() {
        const hasSelection = servers.count > 0 && list.currentIndex >= 0
        const readOnly = hasSelection && root.detail && root.detail.readOnly === true

        if (menu.mode === "confirm") {
            return [
                { "label": qsTr("Sil"), "action": "confirm", "danger": true },
                { "label": qsTr("Vazgeç"), "action": "cancel" }
            ]
        }

        return [
            { "label": qsTr("Yeni sunucu"), "icon": "+", "action": "new" },
            { "label": qsTr("Düzenle"), "icon": "✎", "action": "edit", "enabled": hasSelection },
            { "label": qsTr("Bağlantıyı dene"), "icon": "↻", "action": "test", "enabled": hasSelection },
            { "label": qsTr("Kâtip'e sor"), "icon": "pen", "action": "assistant", "enabled": hasSelection },
            { "label": qsTr("Sil"), "icon": "✕", "action": "remove",
              "enabled": hasSelection && !readOnly, "danger": true },
            { "label": qsTr("Yenile"), "icon": "↻", "action": "refresh" }
        ]
    }

    function runMenuAction(index) {
        const items = menu.model
        if (!items || index < 0 || index >= items.length)
            return
        const action = items[index] && items[index].action !== undefined ? String(items[index].action) : ""

        if (action === "remove") {
            menu.mode = "confirm"
            return
        }

        menu.close()

        if (action === "new") {
            root.openForm("")
        } else if (action === "edit") {
            root.editCurrent()
        } else if (action === "assistant") {
            root.assistantRequested()
        } else if (action === "test") {
            root.testCurrent()
        } else if (action === "confirm") {
            root.removeCurrent()
        } else if (action === "refresh") {
            root.refresh()
        }
    }

    // While the form is open START saves instead of opening the menu.
    function openMenu() {
        if (hostKeyDialog.visible || root.checking)
            return
        if (root.formOpen) {
            form.save()
            return
        }
        menu.mode = "main"
        menu.open()
    }

    function prevSection() {
        // The group behind must not change while a dialog, the form or the menu is open.
        if (hostKeyDialog.visible || root.checking || root.formOpen || menu.opened)
            return
        root.stepGroup(-1)
    }

    function nextSection() {
        // The group behind must not change while a dialog, the form or the menu is open.
        if (hostKeyDialog.visible || root.checking || root.formOpen || menu.opened)
            return
        root.stepGroup(1)
    }

    function back() {
        if (hostKeyDialog.visible || root.checking) {
            root.cancelCheck()
            return true
        }
        if (root.formOpen)
            return form.back()
        if (menu.opened) {
            menu.close()
            return true
        }
        return root.closeSearch()
    }

    function handleKey(event) {
        if (event.key === Qt.Key_Escape) {
            if (root.back())
                event.accepted = true
            return
        }
        if (hostKeyDialog.visible)
            return
        if (root.checking)
            return
        if (root.formOpen || menu.opened)
            return
        if (root.searchOpen) {
            if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
                root.moveSelection(event.key === Qt.Key_Down ? 1 : -1)
                event.accepted = true
            }
            return
        }

        switch (event.key) {
        case Qt.Key_Up:
            root.moveSelection(-1)
            event.accepted = true
            break
        case Qt.Key_Down:
            root.moveSelection(1)
            event.accepted = true
            break
        case Qt.Key_Left:
            root.prevSection()
            event.accepted = true
            break
        case Qt.Key_Right:
            root.nextSection()
            event.accepted = true
            break
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.connectCurrent(false)
            event.accepted = true
            break
        case Qt.Key_Y:
            root.connectCurrent(true)
            event.accepted = true
            break
        case Qt.Key_X:
            root.editCurrent()
            event.accepted = true
            break
        case Qt.Key_Slash:
            root.openSearch()
            event.accepted = true
            break
        }
    }

    Keys.onPressed: (event) => root.handleKey(event)

    Connections {
        target: servers
        ignoreUnknownSignals: true
        function onLastErrorChanged() {
            if (servers.lastError.length > 0)
                toast.show(servers.lastError, "error")
        }
    }

    Connections {
        target: tools
        ignoreUnknownSignals: true
        function onTestFinished(ok, message) {
            var text = message.length > 0 ? message
                                          : (ok ? qsTr("Bağlantı kuruldu") : qsTr("Bağlantı kurulamadı"))
            toast.show(text, ok ? "ok" : "error")
        }
    }

    Connections {
        target: hostKeyCheck
        ignoreUnknownSignals: true
        function onResult(alias, verdict, info) {
            root.checking = false
            if (String(alias) !== root.pendingAlias)
                return
            if (verdict === "known" || verdict === "skip") {
                root.requestConnect(root.pendingAlias)
            } else if (verdict === "new") {
                hostKeyDialog.open("new", info)
            } else if (verdict === "changed") {
                hostKeyDialog.open("changed", info)
            } else if (verdict === "invalid") {
                toast.show(qsTr("Geçersiz sunucu adı"), "error")
                root.pendingAlias = ""
                root.pendingNewTab = false
            } else {
                root.pendingAlias = ""
                root.pendingNewTab = false
            }
        }
    }

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "ssh"
        icon: "server"
        title: "SSH"

        trailing: [
            Rectangle {
                id: searchChip
                visible: !root.searchOpen
                width: 58
                height: 28
                radius: 7
                color: Theme.panel
                border.width: 1
                border.color: Theme.border

                Text {
                    anchors.centerIn: parent
                    text: "/ " + qsTr("ara")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: root.openSearch()
                }
            },
            Rectangle {
                id: searchBox
                visible: root.searchOpen
                width: 170
                height: 28
                radius: 7
                color: Theme.panel
                border.width: 1
                border.color: searchInput.activeFocus ? Theme.appColor("ssh") : Theme.border

                TextInput {
                    id: searchInput
                    anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                    verticalAlignment: TextInput.AlignVCenter
                    color: Theme.text
                    selectionColor: Theme.appColor("ssh")
                    selectedTextColor: Theme.bg
                    font { family: Theme.mono; pixelSize: 12 }
                    onTextEdited: servers.search = text
                    // The arrow must not move the cursor of the page at the ends of the text.
                    Keys.priority: Keys.AfterItem
                    Keys.onPressed: (event) => {
                        if (event.key === Qt.Key_Left || event.key === Qt.Key_Right)
                            event.accepted = true
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: searchInput.text.length === 0
                        text: qsTr("ara…")
                        color: Theme.muted
                        font: searchInput.font
                    }
                }
            },
            Rectangle {
                id: newButton
                width: 78
                height: 28
                radius: 7
                color: Theme.appColor("ssh")

                Text {
                    anchors.centerIn: parent
                    text: qsTr("+ Yeni")
                    color: Theme.ink
                    font { family: Theme.mono; pixelSize: 12; bold: true }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: root.openForm("")
                }
            }
        ]
    }

    ServerList {
        id: list
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        model: servers
        onActivated: (alias) => root.connectTo(alias, false)
        onEditRequested: (alias) => root.openForm(alias)
    }

    ServerForm {
        id: form
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: hintBar.top }
        servers: servers
        tools: tools
        onClosed: {
            root.refresh()
            root.restoreFocus()
        }
        onMessage: (text, severity) => toast.show(text, severity)
        onTerminalRequested: (command) => root.terminalRequested(command)
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
        exits: !root.searchOpen
    }

    KToast {
        id: toast
        z: 15
        anchors { horizontalCenter: parent.horizontalCenter; bottom: hintBar.top; bottomMargin: 8 }
    }

    KActionSheet {
        id: menu
        z: 20
        anchors.fill: parent
        kind: "ssh"
        title: menu.mode === "confirm" ? qsTr("Sunucu silinsin mi?") : qsTr("SSH")
        subtitle: menu.mode === "confirm" && root.detail && root.detail.alias !== undefined
                  ? String(root.detail.alias) : ""
        model: root.menuModel()

        // Menu step: the main list or the confirmation for deleting.
        property string mode: "main"

        onTriggered: (index) => root.runMenuAction(index)
        onClosed: root.restoreFocus()
    }

    HostKeyDialog {
        id: hostKeyDialog
        z: 30
        anchors.fill: parent

        onAccepted: {
            const alias = root.pendingAlias
            if (alias.length === 0) {
                hostKeyDialog.close()
                root.restoreFocus()
                return
            }
            if (!hostKeyCheck.accept(alias)) {
                toast.show(qsTr("Anahtar kaydedilemedi: %1").arg(hostKeyCheck.lastError), "error")
                hostKeyCheck.cancel(alias)
                root.pendingAlias = ""
                root.pendingNewTab = false
                hostKeyDialog.close()
                root.restoreFocus()
                return
            }
            hostKeyDialog.close()
            root.requestConnect(alias)
        }

        onCancelled: root.cancelCheck()
    }
}
