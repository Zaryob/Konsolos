import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// Terminal uygulamasının kökü. Kabuk bunu yükler.
FocusScope {
    id: root
    objectName: "terminalApp"
    implicitWidth: 640
    implicitHeight: 456
    // Kabuk forceActiveFocus() çağırınca odak görünüme iner.
    focus: true

    property alias tabs: tabModel
    property bool showSectionKeys: true
    property bool showOwnHints: true
    property bool reopenOnLastClose: true
    property var initialCommand: []
    // Oyun tuşu kipi: A/B/L/R kabuktan gelir, metin girişi kapalıdır.
    property bool gamepadMode: false

    readonly property bool menuOpen: panel.visible
    readonly property string statusText: qsTr("%n sekme", "", tabs.count)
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
                     { key: "B", label: qsTr("Geri") },
                     { key: "L/R", label: qsTr("Sekme") },
                     { key: "START", label: qsTr("Görünüm"), trailing: true } ]
        }
        return [ { key: "START", label: qsTr("Görünüm") },
                 { key: "ScrollLock", label: qsTr("Oyun tuşları") },
                 { key: "SELECT", label: qsTr("Geçiş"), trailing: true } ]
    }

    signal allTabsClosed()

    // Oto modda kullanıcı tuş çubuğunu kapattı mı
    property bool keyBarHidden: false
    readonly property bool keyBarVisible: {
        var mode = TerminalSettings.keybarMode
        if (mode === "show")
            return true
        if (mode === "hide")
            return false
        return !keyBarHidden
    }

    function newTab(command, sshHost) {
        var index = tabModel.newTab(command ? command : [], sshHost ? sshHost : "")
        var session = tabModel.sessionAt(index)
        if (session) {
            session.fontFamily = TerminalSettings.fontFamily
            session.fontSize = TerminalSettings.fontSize
            session.theme = TerminalSettings.theme
            session.cursorStyle = TerminalSettings.cursorStyle
        }
        return index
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

    function back() {
        if (panel.visible) {
            panel.close()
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

    // ScrollLock oyun tuşu kipini açar/kapatır; görünümden önce yakalanır.
    function handleKey(event) {
        if (event.key !== Qt.Key_ScrollLock)
            return false
        toggleGamepadMode()
        event.accepted = true
        return true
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

    Item {
        id: terminalArea
        anchors { left: parent.left; right: parent.right; top: tabBar.bottom }
        height: Math.max(0, root.height - tabBar.height - statusLine.height
                         - (root.keyBarVisible ? keyBar.height : 0))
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

            // Kabuk metin alanı sanmasın: oyun tuşu kipinde A/B/L/R bize gelir.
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

    Shortcut {
        sequence: "Ctrl+Shift+T"
        context: Qt.WindowShortcut
        enabled: root.visible
        onActivated: {
            root.newTab()
            root.focusTerminal()
        }
    }
    Shortcut {
        sequence: "Ctrl+PgUp"
        context: Qt.WindowShortcut
        enabled: root.visible
        onActivated: tabModel.previous()
    }
    Shortcut {
        sequence: "Ctrl+PgDown"
        context: Qt.WindowShortcut
        enabled: root.visible
        onActivated: tabModel.next()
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
