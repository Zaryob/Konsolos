import QtQuick
import Konsolos.Common

FocusScope {
    id: page

    property bool shown: false

    signal message(string text, string severity)

    function focusList() {
        grid.forceActiveFocus()
    }

    function indexOfTheme(id) {
        const list = ThemeStore.themes
        if (!list)
            return 0
        for (let i = 0; i < list.length; ++i) {
            if (list[i].id === id)
                return i
        }
        return 0
    }

    function restoreCursor() {
        const list = ThemeStore.themes
        if (!list || list.length === 0)
            return
        const idx = indexOfTheme(ThemeStore.current)
        grid.currentIndex = Math.max(0, Math.min(idx, list.length - 1))
    }

    function applyTheme(id) {
        if (!ThemeStore.select(id))
            message(qsTr("Tema uygulanamadı"), "error")
    }

    function applyCurrent() {
        const list = ThemeStore.themes
        const idx = grid.currentIndex
        if (!list || idx < 0 || idx >= list.length)
            return
        applyTheme(list[idx].id)
    }

    onShownChanged: {
        if (!shown)
            return
        ThemeStore.refresh()
        restoreCursor()
    }

    Connections {
        target: ThemeStore

        function onThemesChanged() {
            // Array models reset currentIndex, restore it once the view refilled.
            const anchor = ThemeStore.current
            Qt.callLater(function() {
                const list = ThemeStore.themes
                if (!list || list.length === 0)
                    return
                const idx = page.indexOfTheme(anchor)
                grid.currentIndex = Math.max(0, Math.min(idx, list.length - 1))
            })
        }
    }

    Text {
        id: hint
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 12
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        text: qsTr("Renkler bütün ekranlarda hemen değişir.")
        color: Theme.textDim
        font.family: Theme.mono
        font.pixelSize: 12
        elide: Text.ElideRight
    }

    GridView {
        id: grid
        anchors.top: hint.bottom
        anchors.topMargin: 8
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.bottomMargin: 12

        clip: true
        focus: true
        keyNavigationWraps: false
        cellWidth: width / 4
        cellHeight: 150
        model: ThemeStore.themes

        // The last row may be short: go to its last theme instead of staying put.
        Keys.onDownPressed: (event) => {
            if (currentIndex + 4 < count || Math.floor(currentIndex / 4) === Math.floor((count - 1) / 4))
                event.accepted = false
            else
                currentIndex = count - 1
        }
        Keys.onReturnPressed: page.applyCurrent()
        Keys.onEnterPressed: page.applyCurrent()
        Keys.onSpacePressed: page.applyCurrent()

        delegate: Item {
            id: cell
            width: grid.cellWidth
            height: grid.cellHeight

            readonly property var themeData: modelData
            readonly property int themeIndex: index
            readonly property bool cursor: GridView.isCurrentItem

            ThemeCard {
                anchors.fill: parent
                anchors.margins: 6
                modelData: cell.themeData
                index: cell.themeIndex
                chosen: cell.themeData.id === ThemeStore.current
                highlighted: cell.cursor
                onClicked: {
                    grid.currentIndex = cell.themeIndex
                    page.applyTheme(cell.themeData.id)
                }
            }
        }
    }
}
