import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// Root of the terminal app. The shell loads this.
FocusScope {
    id: root
    objectName: "terminalApp"
    implicitWidth: 640
    implicitHeight: 456
    // When the shell calls forceActiveFocus(), focus goes down to the view.
    focus: true

    property alias tabs: tabModel
    property bool showSectionKeys: true
    property bool showOwnHints: true
    property bool reopenOnLastClose: true
    property var initialCommand: []
    // Game key mode: A/B/L/R come from the shell and text input is off.
    property bool gamepadMode: false
    // The assistant panel is supplied by the shell; the terminal does not
    // depend on the assistant module. Ctrl+Shift+K opens and closes it.
    property Component assistantComponent: null
    property bool assistantOpen: false

    readonly property bool menuOpen: panel.visible
    readonly property string statusText: qsTr("%n sekme", "", tabs.count)
    readonly property var currentSsh: {
        var session = tabModel.currentSession
        return session ? session.sshInfo : null
    }
    readonly property var reconnectAlert: {
        for (var i = 0; i < tabModel.count; ++i) {
            if (i === tabModel.currentIndex)
                continue
            var session = tabModel.sessionAt(i)
            if (session && session.reconnecting) {
                return {
                    "index": i,
                    "number": i + 1,
                    "alias": session.sshHost,
                    "seconds": session.reconnectInSeconds,
                    "attempt": session.reconnectAttempt,
                    "max": session.reconnectMax
                }
            }
        }
        return null
    }
    readonly property var switcherTabs: {
        const list = []
        for (let i = 0; i < tabModel.count; ++i) {
            const session = tabModel.sessionAt(i)
            list.push({ "title": (session && session.title !== undefined) ? String(session.title) : "",
                        "time": "" })
        }
        return list
    }
    readonly property var hints: {
        if (menuOpen) {
            return [ { key: "✛", label: qsTr("Seç") },
                     { key: "A", label: qsTr("Uygula") },
                     { key: "B", label: qsTr("Kapat") },
                     { key: "X", label: qsTr("Hepsine") },
                     { key: "L/R", label: qsTr("Bölüm") },
                     { key: "START", label: qsTr("Panel"), trailing: true } ]
        }
        if (gamepadMode) {
            return [ { key: "A", label: qsTr("Enter") },
                     { key: "B", label: qsTr("Ana ekran") },
                     { key: "L/R", label: qsTr("Sekme") },
                     { key: "START", label: qsTr("Görünüm"), trailing: true } ]
        }
        return [ { key: "START", label: qsTr("Görünüm") },
                 { key: "ScrollLock", label: qsTr("Oyun tuşları") },
                 { key: "SELECT", label: qsTr("Geçiş"), trailing: true } ]
    }

    signal allTabsClosed()

    // Whether the user closed the key bar in automatic mode
    property bool keyBarHidden: false
    readonly property bool keyBarVisible: {
        var mode = TerminalSettings.keybarMode
        if (mode === "show")
            return true
        if (mode === "hide")
            return false
        return !keyBarHidden
    }

    function newTab(command, sshHost, directory) {
        var index = tabModel.newTab(command ? command : [], sshHost ? sshHost : "",
                                    directory ? directory : "")
        var session = tabModel.sessionAt(index)
        if (session) {
            session.fontFamily = TerminalSettings.fontFamily
            session.fontSize = TerminalSettings.fontSize
            session.theme = TerminalSettings.theme
            session.cursorStyle = TerminalSettings.cursorStyle
        }
        return index
    }

    function closeCurrentTab() {
        if (tabModel.count <= 0)
            return
        if (typeof tabModel.closeCurrent === "function") {
            tabModel.closeCurrent()
            return
        }
        if (typeof tabModel.closeCurrentTab === "function") {
            tabModel.closeCurrentTab()
            return
        }
        if (typeof tabModel.closeTab === "function")
            tabModel.closeTab(tabModel.currentIndex)
    }

    function activateTab(index) {
        if (index < 0 || index >= tabModel.count)
            return
        tabModel.currentIndex = index
        focusTerminal()
    }

    function openMenu() {
        if (panel.visible)
            panel.close()
        else
            panel.open()
    }

    function prevSection() {
        if (panel.visible)
            panel.prevSection()
        else
            tabModel.previous()
    }

    function nextSection() {
        if (panel.visible)
            panel.nextSection()
        else
            tabModel.next()
    }

    function toggleAssistant() {
        if (!root.assistantComponent)
            return false
        root.assistantOpen = !root.assistantOpen
        if (!root.assistantOpen)
            root.focusTerminal()
        return true
    }

    function back() {
        if (root.assistantOpen) {
            root.assistantOpen = false
            root.focusTerminal()
            return true
        }
        if (panel.visible) {
            panel.close()
            return true
        }
        if (tabModel.currentSession && tabModel.currentSession.reconnecting) {
            tabModel.currentSession.cancelReconnect()
            return true
        }
        if (terminalView.hasSelection) {
            terminalView.clearSelection()
            return true
        }
        return false
    }

    function focusTerminal() {
        terminalView.forceActiveFocus()
    }

    function toggleGamepadMode() {
        gamepadMode = !gamepadMode
    }

    // ScrollLock and tab shortcuts; caught before the view.
    function handleKey(event) {
        if (event.key === Qt.Key_ScrollLock) {
            toggleGamepadMode()
            event.accepted = true
            return true
        }

        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0

        if (ctrl && shift && event.key === Qt.Key_K) {
            if (root.toggleAssistant()) {
                event.accepted = true
                return true
            }
            return false
        }
        if (ctrl && shift && event.key === Qt.Key_T) {
            root.newTab()
            root.focusTerminal()
            event.accepted = true
            return true
        }
        if (ctrl && shift && event.key === Qt.Key_W) {
            closeCurrentTab()
            event.accepted = true
            return true
        }
        if (ctrl && event.key === Qt.Key_PageUp) {
            tabModel.previous()
            event.accepted = true
            return true
        }
        if (ctrl && event.key === Qt.Key_PageDown) {
            tabModel.next()
            event.accepted = true
            return true
        }
        return false
    }

    Keys.onPressed: (event) => root.handleKey(event)

    TerminalTabs {
        id: tabModel
        onLastTabClosed: {
            if (root.reopenOnLastClose)
                root.newTab()
            else
                root.allTabsClosed()
        }
    }

    Binding {
        target: tabModel
        property: "rows"
        value: terminalView.gridRows
    }
    Binding {
        target: tabModel
        property: "columns"
        value: terminalView.gridColumns
    }
    Binding {
        target: tabModel
        property: "viewVisible"
        value: root.visible
    }

    TerminalTabBar {
        id: tabBar
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 32
        tabs: tabModel
        showSectionKeys: root.showSectionKeys
        onNewTabRequested: {
            root.newTab()
            root.focusTerminal()
        }
        onTabClicked: function(index) {
            tabModel.currentIndex = index
            root.focusTerminal()
        }
    }

    Rectangle {
        id: sshStrip
        readonly property var ssh: root.currentSsh
        anchors { left: parent.left; right: parent.right; top: tabBar.bottom }
        height: 28
        visible: tabModel.currentSession !== null && tabModel.currentSession.sshHost !== ""
        color: Theme.appTint("ssh")

        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 1
            color: Theme.infoTint
        }

        Row {
            anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
            spacing: 10

            KIcon {
                name: "lock"
                color: Theme.appColor("ssh")
                size: 12
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: sshStrip.ssh ? sshStrip.ssh.target : ""
                color: Theme.text
                font { family: Theme.mono; pixelSize: 11; bold: true }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: sshStrip.ssh !== null && sshStrip.ssh.keyLabel.length > 0
                text: sshStrip.ssh ? sshStrip.ssh.keyLabel : ""
                color: Theme.infoText
                font { family: Theme.mono; pixelSize: 11 }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: sshStrip.ssh !== null && sshStrip.ssh.latencyText.length > 0
                text: sshStrip.ssh ? sshStrip.ssh.latencyText : ""
                color: Theme.infoText
                font { family: Theme.mono; pixelSize: 11 }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: sshStrip.ssh !== null && sshStrip.ssh.forwards.length > 0
                text: sshStrip.ssh ? sshStrip.ssh.forwards : ""
                color: Theme.infoText
                font { family: Theme.mono; pixelSize: 11 }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: sshStrip.ssh !== null && sshStrip.ssh.tmuxName.length > 0
                text: sshStrip.ssh ? "tmux: " + sshStrip.ssh.tmuxName : ""
                color: Theme.infoText
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        Text {
            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
            text: sshStrip.ssh ? sshStrip.ssh.durationText : ""
            color: Theme.infoText
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    Item {
        id: terminalArea
        anchors {
            left: parent.left
            right: parent.right
            top: sshStrip.visible ? sshStrip.bottom : tabBar.bottom
            bottom: reconnectBanner.visible ? reconnectBanner.top : statusLine.top
        }
        clip: true

        Rectangle {
            anchors.fill: parent
            color: {
                var info = TerminalSettings.themeInfo(tabs.currentSession
                                                      ? tabs.currentSession.theme
                                                      : TerminalSettings.theme)
                return (info && info.bg) ? info.bg : Theme.bg
            }
        }

        TerminalView {
            id: terminalView
            objectName: "terminalView"
            anchors.fill: parent
            anchors { leftMargin: 8; rightMargin: 8; topMargin: 6; bottomMargin: 6 }
            focus: true

            // The shell must not take this for a text field: in game key mode A/B/L/R come to us.
            acceptsText: !root.gamepadMode
            Keys.onPressed: (event) => root.handleKey(event)

            session: tabModel.currentSession
            font.family: TerminalSettings.resolvedFamily(session ? session.fontFamily : TerminalSettings.fontFamily)
            font.pixelSize: session ? session.fontSize : TerminalSettings.fontSize
            lineHeight: TerminalSettings.lineHeightFor(session ? session.fontSize : TerminalSettings.fontSize)
            cursorStyle: session ? session.cursorStyle : TerminalSettings.cursorStyle
            cursorColor: TerminalSettings.themeInfo(session ? session.theme : TerminalSettings.theme).cursor

            onTapped: {
                if (TerminalSettings.keybarMode === "auto")
                    root.keyBarHidden = false
            }
            onKeyboardUsed: {
                if (TerminalSettings.keybarMode === "auto")
                    root.keyBarHidden = true
            }
        }

        Rectangle {
            id: scrollIndicator
            visible: terminalView.scrollbackSize > 0
            x: terminalArea.width - 6
            width: 3
            radius: 2
            color: Theme.keycap
            height: {
                if (terminalView.scrollbackSize <= 0)
                    return 24
                var area = terminalArea.height
                return Math.max(24, area * terminalView.gridRows
                                / (terminalView.gridRows + terminalView.scrollbackSize))
            }
            y: {
                if (terminalView.scrollbackSize <= 0)
                    return terminalArea.height - height
                var span = terminalArea.height - height
                var ratio = Math.min(1, Math.max(0, terminalView.scrollOffset / terminalView.scrollbackSize))
                return span * (1 - ratio)
            }
        }

        LockBadge {
            id: lockBadge
            anchors { right: parent.right; rightMargin: 12; top: parent.top; topMargin: 10 }
            visible: terminalView.session !== null
                     && (terminalView.session.stickyCtrl || terminalView.session.stickyAlt)
            text: {
                if (!terminalView.session)
                    return ""
                if (terminalView.session.stickyCtrl && terminalView.session.stickyAlt)
                    return qsTr("Ctrl+Alt kilitli · sonraki tuş")
                if (terminalView.session.stickyCtrl)
                    return qsTr("Ctrl kilitli · sonraki tuş")
                return qsTr("Alt kilitli · sonraki tuş")
            }
        }

        LockBadge {
            anchors {
                right: parent.right
                rightMargin: 12
                top: lockBadge.visible ? lockBadge.bottom : parent.top
                topMargin: lockBadge.visible ? 6 : 10
            }
            visible: root.gamepadMode
            text: qsTr("Oyun tuşu kipi · ScrollLock")
        }
    }

    Rectangle {
        id: reconnectBanner
        readonly property var alert: root.reconnectAlert
        visible: alert !== null
        anchors {
            left: parent.left
            right: parent.right
            bottom: statusLine.top
            leftMargin: 10
            rightMargin: 10
            bottomMargin: 8
        }
        height: 50
        radius: 9
        color: Theme.warnTint
        border.width: 1
        border.color: Theme.accent
        z: 6

        MouseArea {
            anchors.fill: parent
            onClicked: {
                if (reconnectBanner.alert)
                    root.activateTab(reconnectBanner.alert.index)
            }
        }

        Row {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 10

            Rectangle {
                width: 18
                height: 18
                radius: 9
                color: Theme.accent
                anchors.verticalCenter: parent.verticalCenter
                Text {
                    anchors.centerIn: parent
                    text: "!"
                    color: Theme.bg
                    font { family: Theme.mono; pixelSize: 12; bold: true }
                }
            }

            Column {
                width: parent.width - 28
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                Text {
                    width: parent.width
                    text: reconnectBanner.alert
                          ? qsTr("Sekme %1 · %2 bağlantısı koptu")
                                .arg(reconnectBanner.alert.number)
                                .arg(reconnectBanner.alert.alias)
                          : ""
                    color: Theme.accentText
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 12; bold: true }
                }
                Text {
                    width: parent.width
                    text: reconnectBanner.alert
                          ? qsTr("%1 sn sonra yeniden denenecek (%2/%3)")
                                .arg(reconnectBanner.alert.seconds)
                                .arg(reconnectBanner.alert.attempt)
                                .arg(reconnectBanner.alert.max)
                          : ""
                    color: Theme.accentSoft
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }
        }
    }

    TerminalStatusLine {
        id: statusLine
        anchors {
            left: parent.left; right: parent.right; bottom: parent.bottom
            bottomMargin: root.keyBarVisible ? keyBar.height : 0
        }
        height: 22
        visible: !root.menuOpen
        session: tabModel.currentSession
        columns: tabModel.columns
        rows: tabModel.rows
    }

    TerminalKeyBar {
        id: keyBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 42
        visible: root.keyBarVisible && !root.menuOpen
        session: tabModel.currentSession
        onHideRequested: {
            if (TerminalSettings.keybarMode === "auto")
                root.keyBarHidden = true
            root.focusTerminal()
        }
        onFocusRequested: root.focusTerminal()
    }

    HintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 30
        barHeight: 30
        visible: root.menuOpen && root.showOwnHints

        Item {
            width: selectHint.implicitWidth
            height: selectHint.implicitHeight
            KeyHint {
                id: selectHint
                key: "✛"
                label: qsTr("Seç")
            }
        }
        Item {
            width: applyHint.implicitWidth
            height: applyHint.implicitHeight
            KeyHint {
                id: applyHint
                key: "A"
                label: qsTr("Uygula")
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    panel.applyTab()
                    panel.close()
                }
            }
        }
        Item {
            width: closeHint.implicitWidth
            height: closeHint.implicitHeight
            KeyHint {
                id: closeHint
                key: "B"
                label: qsTr("Kapat")
            }
            MouseArea {
                anchors.fill: parent
                onClicked: panel.close()
            }
        }
        Item {
            width: allHint.implicitWidth
            height: allHint.implicitHeight
            KeyHint {
                id: allHint
                key: "X"
                label: qsTr("Hepsine")
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    panel.applyAll()
                    panel.close()
                }
            }
        }
        Item {
            width: sectionHint.implicitWidth
            height: sectionHint.implicitHeight
            KeyHint {
                id: sectionHint
                key: "L/R"
                label: qsTr("Bölüm")
            }
        }

        trailing: [
            KeyHint { key: "START"; label: qsTr("Panel") }
        ]
    }

    AppearancePanel {
        id: panel
        z: 10
        anchors { right: parent.right; top: tabBar.bottom; bottom: hintBar.top }
        session: tabModel.currentSession
        settings: TerminalSettings
        tabs: tabModel
        gridWidth: terminalView.width
        gridHeight: terminalView.height
        onCloseRequested: panel.close()
        onVisibleChanged: {
            if (!panel.visible)
                root.focusTerminal()
        }
    }

    Loader {
        id: assistantLoader
        z: 11
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: item ? item.implicitHeight : 0
        active: root.assistantOpen && root.assistantComponent !== null
        sourceComponent: root.assistantComponent
        onLoaded: {
            item.session = Qt.binding(() => tabModel.currentSession)
            item.closeRequested.connect(() => root.back())
            item.insertRequested.connect((text) => {
                // Typed on the command line without Enter; the user runs it.
                if (tabModel.currentSession)
                    tabModel.currentSession.sendText(text)
                root.back()
            })
            item.open()
        }
    }

    Component.onCompleted: {
        if (tabModel.count > 0)
            return
        if (root.initialCommand && root.initialCommand.length > 0)
            root.newTab(root.initialCommand, "")
        else
            root.newTab()
    }
}
