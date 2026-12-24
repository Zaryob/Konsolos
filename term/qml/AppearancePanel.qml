import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// Appearance panel: works on pending values and writes them to the tab or the settings when applied.
Rectangle {
    id: root

    property var session: null
    property var settings: TerminalSettings
    property var tabs: null
    property int gridWidth: 624
    property int gridHeight: 348

    signal closeRequested()

    property int section: 0
    property int cursorFamily: 0
    property int cursorSize: 0
    property int cursorTheme: 0
    property int cursorMode: 0

    property string pendingFamily: settings ? settings.fontFamily : ""
    property int pendingSize: settings ? settings.fontSize : 13
    property string pendingTheme: settings ? settings.theme : "system"
    property string pendingCursor: settings ? settings.cursorStyle : "block"

    width: 372
    color: Theme.sheetBg
    visible: false

    function cursorFor(index) {
        switch (index) {
        case 0: return cursorFamily
        case 1: return cursorSize
        case 2: return cursorTheme
        default: return cursorMode
        }
    }

    function setCursorFor(index, value) {
        switch (index) {
        case 0: cursorFamily = value; break
        case 1: cursorSize = value; break
        case 2: cursorTheme = value; break
        default: cursorMode = value; break
        }
    }

    function optionCount() {
        if (!root.settings)
            return 0
        switch (section) {
        case 0: return root.settings.fontFamilies.length
        case 1: return root.settings.fontSizes.length
        case 2: return root.settings.themes.length
        default: return 4
        }
    }

    function themeIndex(id) {
        if (!root.settings)
            return 0
        const list = root.settings.themes
        for (let i = 0; i < list.length; ++i) {
            if (list[i].id === id)
                return i
        }
        return 0
    }

    function gridText(size) {
        if (!root.settings)
            return ""
        const grid = root.settings.gridFor(root.pendingFamily, size, root.gridWidth, root.gridHeight)
        if (!grid)
            return ""
        return grid.width + "×" + grid.height
    }

    function keybarLabel() {
        if (root.settings && root.settings.keybarMode === "show")
            return qsTr("çubuk: açık")
        return qsTr("çubuk: oto")
    }

    function toggleKeybarMode() {
        if (!root.settings)
            return
        root.settings.keybarMode = root.settings.keybarMode === "show" ? "auto" : "show"
    }

    function choose() {
        if (!root.settings)
            return
        const current = cursorFor(section)
        if (section === 0) {
            const families = root.settings.fontFamilies
            if (current >= 0 && current < families.length && root.settings.fontAvailable(families[current]))
                pendingFamily = families[current]
        } else if (section === 1) {
            const sizes = root.settings.fontSizes
            if (current >= 0 && current < sizes.length)
                pendingSize = sizes[current]
        } else if (section === 2) {
            const themes = root.settings.themes
            if (current >= 0 && current < themes.length)
                pendingTheme = themes[current].id
        } else {
            if (current === 0)
                pendingCursor = "block"
            else if (current === 1)
                pendingCursor = "bar"
            else if (current === 2)
                toggleKeybarMode()
            else
                root.settings.keybarMode = "hide"
        }
    }

    function pick(sectionIndex, optionIndex) {
        root.section = sectionIndex
        setCursorFor(sectionIndex, optionIndex)
        choose()
    }

    function moveLeft() {
        const current = cursorFor(section)
        if (current > 0) {
            setCursorFor(section, current - 1)
            choose()
        }
    }

    function moveRight() {
        const current = cursorFor(section)
        if (current + 1 < optionCount()) {
            setCursorFor(section, current + 1)
            choose()
        }
    }

    function prevSection() {
        section = (section + 3) % 4
        ensureSectionVisible()
    }

    function nextSection() {
        section = (section + 1) % 4
        ensureSectionVisible()
    }

    function applyTab() {
        if (!root.session)
            return
        root.session.fontFamily = pendingFamily
        root.session.fontSize = pendingSize
        root.session.theme = pendingTheme
        root.session.cursorStyle = pendingCursor
    }

    function applyAll() {
        const model = root.tabs
        if (model) {
            for (let i = 0; i < model.count; ++i) {
                const item = model.sessionAt(i)
                if (!item)
                    continue
                item.fontFamily = pendingFamily
                item.fontSize = pendingSize
                item.theme = pendingTheme
                item.cursorStyle = pendingCursor
            }
        } else {
            applyTab()
        }
        if (root.settings) {
            root.settings.fontFamily = pendingFamily
            root.settings.fontSize = pendingSize
            root.settings.theme = pendingTheme
            root.settings.cursorStyle = pendingCursor
        }
    }

    function open() {
        if (root.session) {
            pendingFamily = root.session.fontFamily
            pendingSize = root.session.fontSize
            pendingTheme = root.session.theme
            pendingCursor = root.session.cursorStyle
        } else if (root.settings) {
            pendingFamily = root.settings.fontFamily
            pendingSize = root.settings.fontSize
            pendingTheme = root.settings.theme
            pendingCursor = root.settings.cursorStyle
        }
        if (root.settings) {
            cursorFamily = Math.max(0, root.settings.fontFamilies.indexOf(pendingFamily))
            cursorSize = Math.max(0, root.settings.fontSizes.indexOf(pendingSize))
        } else {
            cursorFamily = 0
            cursorSize = 0
        }
        cursorTheme = themeIndex(pendingTheme)
        cursorMode = pendingCursor === "bar" ? 1 : 0
        section = 0
        visible = true
        forceActiveFocus()
        ensureSectionVisible()
    }

    function close() {
        visible = false
    }

    function ensureSectionVisible() {
        // All four sections fit without scrolling.
    }

    Keys.onPressed: function(event) {
        if (event.key === Qt.Key_Left) {
            root.moveLeft()
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            root.moveRight()
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            root.prevSection()
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            root.nextSection()
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            root.applyTab()
            root.closeRequested()
            event.accepted = true
        } else if (event.key === Qt.Key_Escape) {
            root.closeRequested()
            event.accepted = true
        } else if (event.text === "a" || event.text === "A") {
            root.applyTab()
            root.closeRequested()
            event.accepted = true
        } else if (event.text === "x" || event.text === "X") {
            root.applyAll()
            root.closeRequested()
            event.accepted = true
        } else if (event.text === "b" || event.text === "B") {
            root.closeRequested()
            event.accepted = true
        }
    }

    Rectangle {
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        width: 2
        color: Theme.accent
    }

    Item {
        id: header
        anchors {
            left: parent.left; right: parent.right; top: parent.top
            leftMargin: 8; rightMargin: 8; topMargin: 10
        }
        height: titleText.implicitHeight

        Text {
            id: titleText
            text: qsTr("Görünüm")
            color: Theme.text
            font { family: Theme.mono; pixelSize: 14; bold: true }
        }
        Text {
            anchors {
                left: titleText.right; leftMargin: 8
                baseline: titleText.baseline
            }
            width: Math.max(0, header.width - titleText.implicitWidth - 8)
            elide: Text.ElideRight
            text: qsTr("yalnız bu sekme · hepsine uygula X")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    Column {
        id: body
        anchors {
            left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom
            leftMargin: 8; rightMargin: 8; topMargin: 4; bottomMargin: 10
        }
        spacing: 4

        // 1. Font
        Rectangle {
            id: sectionFont
            width: body.width
            readonly property bool isCurrent: root.section === 0
            radius: 8
            color: isCurrent ? Theme.panelActive : "transparent"
            border.width: 1
            border.color: isCurrent ? Theme.accent : "transparent"
            implicitHeight: fontColumn.height + 14

            Column {
                id: fontColumn
                x: 8
                y: 7
                width: parent.width - 16
                spacing: 6

                Text {
                    text: qsTr("YAZI TİPİ")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
                }

                Flow {
                    width: parent.width
                    spacing: 6

                    Repeater {
                        model: root.settings ? root.settings.fontFamilies : []
                        delegate: ChoiceButton {
                            readonly property bool available: root.settings ? root.settings.fontAvailable(modelData) : false
                            text: available ? modelData : modelData + qsTr(" · yok")
                            dimmed: !available
                            chosen: root.pendingFamily === modelData
                            highlighted: root.section === 0 && root.cursorFamily === index
                            onClicked: root.pick(0, index)
                        }
                    }
                }
            }
        }

        // 2. Size
        Rectangle {
            id: sectionSize
            width: body.width
            readonly property bool isCurrent: root.section === 1
            radius: 8
            color: isCurrent ? Theme.panelActive : "transparent"
            border.width: 1
            border.color: isCurrent ? Theme.accent : "transparent"
            implicitHeight: sizeColumn.height + 14

            Column {
                id: sizeColumn
                x: 8
                y: 7
                width: parent.width - 16
                spacing: 6

                Text {
                    text: qsTr("BOYUT")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
                }

                Flow {
                    width: parent.width
                    spacing: 6

                    Repeater {
                        model: root.settings ? root.settings.fontSizes : []
                        delegate: ChoiceButton {
                            text: "" + modelData
                            detail: root.pendingSize === modelData ? root.gridText(modelData) : ""
                            chosen: root.pendingSize === modelData
                            highlighted: root.section === 1 && root.cursorSize === index
                            onClicked: root.pick(1, index)
                        }
                    }
                }
            }
        }

        // 3. Theme
        Rectangle {
            id: sectionTheme
            width: body.width
            readonly property bool isCurrent: root.section === 2
            radius: 8
            color: isCurrent ? Theme.panelActive : "transparent"
            border.width: 1
            border.color: isCurrent ? Theme.accent : "transparent"
            implicitHeight: themeColumn.height + 14

            Column {
                id: themeColumn
                x: 8
                y: 7
                width: parent.width - 16
                spacing: 6

                Text {
                    text: qsTr("TEMA")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
                }

                Flow {
                    width: parent.width
                    spacing: 6

                    Repeater {
                        model: root.settings ? root.settings.themes : []
                        delegate: ThemeSwatch {
                            // Two rows of three.
                            width: Math.floor((parent.width - 12) / 3)
                            theme: modelData
                            chosen: root.pendingTheme === modelData.id
                            highlighted: root.section === 2 && root.cursorTheme === index
                            onClicked: root.pick(2, index)
                        }
                    }
                }
            }
        }

        // 4. Cursor and key bar
        Rectangle {
            id: sectionMode
            width: body.width
            readonly property bool isCurrent: root.section === 3
            radius: 8
            color: isCurrent ? Theme.panelActive : "transparent"
            border.width: 1
            border.color: isCurrent ? Theme.accent : "transparent"
            implicitHeight: modeColumn.height + 14

            Column {
                id: modeColumn
                x: 8
                y: 7
                width: parent.width - 16
                spacing: 6

                Text {
                    text: qsTr("İMLEÇ · TUŞ ÇUBUĞU")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
                }

                Flow {
                    width: parent.width
                    spacing: 6

                    ChoiceButton {
                        text: "▮ " + qsTr("blok")
                        chosen: root.pendingCursor === "block"
                        highlighted: root.section === 3 && root.cursorMode === 0
                        onClicked: root.pick(3, 0)
                    }
                    ChoiceButton {
                        text: "▏ " + qsTr("çizgi")
                        chosen: root.pendingCursor === "bar"
                        highlighted: root.section === 3 && root.cursorMode === 1
                        onClicked: root.pick(3, 1)
                    }
                    ChoiceButton {
                        text: root.keybarLabel()
                        chosen: root.settings ? root.settings.keybarMode !== "hide" : false
                        highlighted: root.section === 3 && root.cursorMode === 2
                        onClicked: root.pick(3, 2)
                    }
                    ChoiceButton {
                        text: qsTr("gizle")
                        chosen: root.settings ? root.settings.keybarMode === "hide" : false
                        highlighted: root.section === 3 && root.cursorMode === 3
                        onClicked: root.pick(3, 3)
                    }
                }
            }
        }
    }
}
