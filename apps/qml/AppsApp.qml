import QtQuick
import Konsolos.Common
import Konsolos.Apps

// The Apps screen: the apps added later, not the built-in ones (those are on the home
// screen). Install from a package (X) with a permission screen, remove (Y), filter (L/R).
FocusScope {
    id: root

    property bool active: false
    property int section: 0

    signal launchRequested(var app)

    // Tiles of the working apps for the home screen, in the shape of an apps.json entry.
    readonly property var homeTiles: appRegistry.apps.filter((c) => !c.broken).map((c) => tileFor(c))

    function tileFor(c) {
        return { "id": "app:" + c.id, "title": c.name, "iconPath": c.iconPath, "color": c.accent || Theme.accent,
                 "subtitle": c.version, "command": appRegistry.commandFor(c.id), "community": true }
    }
    function refreshApps() { appRegistry.refresh() }

    readonly property var tabs: [
        { "title": qsTr("Tümü") },
        { "title": qsTr("Topluluk") }, { "title": qsTr("Geliştirici") }
    ]
    readonly property var items: {
        const out = []
        for (const c of appRegistry.apps) {
            const dev = c.developer === true
            if ((root.section === 1 && dev) || (root.section === 2 && !dev)) continue
            out.push({ app: c, title: c.name, iconPath: c.iconPath, color: c.accent || Theme.accent,
                       subtitle: c.broken ? qsTr("bozuk: %1").arg(c.broken) : c.version, badge: dev ? qsTr("geliştirici") : qsTr("topluluk") })
        }
        return out
    }
    readonly property var current: grid.currentIndex >= 0 ? items[grid.currentIndex] : null
    readonly property var hints: {
        const install = { "key": "X", "label": qsTr("Paket kur") }
        const trailing = { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
        if (appRegistry.apps.length === 0)
            return [install, trailing]
        return [{ "key": "✛", "label": qsTr("Seç") }, { "key": "A", "label": qsTr("Aç") }, install,
                { "key": "Y", "label": qsTr("Kaldır") }, { "key": "L/R", "label": qsTr("Süz") }, trailing]
    }
    readonly property string statusText: qsTr("%n uygulama", "", items.length)

    function setSection(i) { section = (i + tabs.length) % tabs.length; grid.currentIndex = 0 }
    function prevSection() { setSection(section - 1) }
    function nextSection() { setSection(section + 1) }
    function openMenu() { appRegistry.refresh() }
    function back() {
        if (install.visible) { install.close(); return true }
        if (removeAsk.visible) { removeAsk.visible = false; return true }
        return false
    }
    function open(item) {
        if (item && !item.app.broken) root.launchRequested(root.tileFor(item.app))
    }

    onActiveChanged: if (active) { appRegistry.refresh(); grid.forceActiveFocus() }
    onActiveFocusChanged: if (activeFocus && !install.visible) grid.forceActiveFocus()

    AppRegistry { id: appRegistry }

    Rectangle { anchors.fill: parent; color: Theme.bg }

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "apps"
        title: qsTr("Uygulamalar")
        icon: "grid"
        tabs: root.tabs
        currentTab: root.section
        trailing: [ Text { text: root.items.length; color: Theme.muted; font { family: Theme.mono; pixelSize: 11 } } ]
    }

    GridView {
        id: grid
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top
                  leftMargin: 8; topMargin: 8 }
        cellWidth: Math.floor(width / 4)
        cellHeight: 124
        clip: true
        focus: true
        keyNavigationWraps: true
        model: root.items
        delegate: Item {
            required property var modelData
            required property int index
            width: grid.cellWidth
            height: grid.cellHeight
            Rectangle {
                anchors { fill: parent; rightMargin: 8; bottomMargin: 8 }
                radius: 10
                readonly property bool sel: parent.GridView.isCurrentItem
                color: sel ? Theme.panelActive : Theme.panel
                border.width: sel ? 2 : 1
                border.color: sel ? parent.modelData.color : Theme.border
                Rectangle {
                    anchors.fill: parent
                    radius: 10
                    visible: parent.parent.modelData.app.developer
                    color: "transparent"
                    border.color: Theme.muted
                    opacity: 0.6
                }
                KIcon {
                    visible: !parent.parent.modelData.iconPath
                    anchors { left: parent.left; top: parent.top; margins: 12 }
                    name: "grid"
                    color: parent.parent.modelData.color
                    size: 24
                }
                Image {
                    visible: !!parent.parent.modelData.iconPath
                    anchors { left: parent.left; top: parent.top; margins: 12 }
                    width: 24; height: 24
                    sourceSize: Qt.size(48, 48)
                    source: parent.parent.modelData.iconPath ? "file://" + parent.parent.modelData.iconPath : ""
                }
                Rectangle {
                    visible: !!parent.parent.modelData.badge
                    anchors { right: parent.right; top: parent.top; margins: 8 }
                    height: 18; width: badge.implicitWidth + 12; radius: 4
                    color: Theme.keycap
                    Text { id: badge; anchors.centerIn: parent; text: parent.parent.parent.modelData.badge || ""
                           color: Theme.textSoft; font { family: Theme.mono; pixelSize: 10 } }
                }
                Column {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12 }
                    spacing: 2
                    Text { width: parent.width; text: parent.parent.parent.modelData.title
                           elide: Text.ElideRight; color: Theme.text; font { family: Theme.mono; pixelSize: 13; weight: Font.Bold } }
                    Text { width: parent.width; text: parent.parent.parent.modelData.subtitle; elide: Text.ElideRight
                           color: Theme.muted; font { family: Theme.mono; pixelSize: 10 } }
                }
                TapHandler { onTapped: { grid.currentIndex = parent.parent.index; root.open(parent.parent.modelData) } }
            }
        }
        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_A || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                root.open(root.current)
            } else if (event.key === Qt.Key_X) {
                install.open()
            } else if (event.key === Qt.Key_Y) {
                if (root.current) removeAsk.visible = true
            } else {
                return
            }
            event.accepted = true
        }
    }

    Column {
        anchors.centerIn: grid
        visible: grid.count === 0
        spacing: 8
        KIcon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: "grid"; size: 32; color: Theme.muted
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Burada henüz uygulama yok")
            color: Theme.text
            font { family: Theme.mono; pixelSize: 14; weight: Font.Bold }
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("İndirdiğin .kpk paketini X ile kur.\nKurulan uygulama ana ekrana da eklenir.")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 12 }
        }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
    }

    InstallSheet {
        id: install
        anchors.fill: parent
        registry: appRegistry
        onClosed: grid.forceActiveFocus()
    }

    // Remove confirmation
    FocusScope {
        id: removeAsk
        anchors.fill: parent
        visible: false
        onVisibleChanged: if (visible) forceActiveFocus(); else grid.forceActiveFocus()
        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_A || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                appRegistry.remove(root.current.app.id)
                visible = false
            } else if (event.key === Qt.Key_B || event.key === Qt.Key_Escape) {
                visible = false
            }
            event.accepted = true
        }
        Rectangle { anchors.fill: parent; color: Theme.scrim }
        Rectangle {
            anchors.centerIn: parent
            width: 380; height: 120; radius: 10
            color: Theme.sheetBg; border.color: Theme.danger
            Column {
                anchors { fill: parent; margins: 16 }
                spacing: 10
                Text { text: qsTr("%1 kaldırılsın mı?").arg(root.current ? root.current.title : ""); color: Theme.text
                       font { family: Theme.mono; pixelSize: 14; weight: Font.Bold } }
                Text { text: qsTr("Uygulama ve kaydettiği veriler silinir."); color: Theme.textSoft
                       font { family: Theme.mono; pixelSize: 11 } }
                Text { text: qsTr("A Kaldır    B Vazgeç"); color: Theme.danger; font { family: Theme.mono; pixelSize: 12; weight: Font.Bold } }
            }
        }
    }
}
