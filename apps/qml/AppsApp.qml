import QtQuick
import Konsolos.Common
import Konsolos.Apps

// The Apps screen: every app, and in a second tab the installed ones.
// Open (A), put on the home screen (Y), install from a package (X), remove (START menu).
FocusScope {
    id: root

    property bool active: false
    property int section: 0

    // Set by the shell.
    property var allTiles: []            // every app: built-in, then installed
    property var homeIds: []
    property var subtitleOf: (app) => app.subtitle || ""

    signal launchRequested(var app)
    signal storePageRequested(string packageName)
    signal placeRequested(var app)       // the shell asks for the place
    signal chosen(int slot, var app)
    signal homeRequested()
    signal assistantRequested()

    // What Katip looks at when it is opened here: the selected app, if the user installed it.
    readonly property var assistantTopic: root.replaced || install.visible ? null : root.topicFor(root.current)
    function topicFor(tile) {
        if (!tile)
            return null
        if (tile.storePackage)
            return { "kind": "package", "subject": tile.storePackage, "title": tile.title, "screen": "Apps screen",
                     "example": qsTr("ör. ne işe yarar?") }
        const app = tile.registryId ? appRegistry.apps.find((c) => c.id === tile.registryId) : null
        if (!app)
            return null
        return { "kind": "app", "subject": app.dir, "title": app.name, "screen": "Apps screen",
                 "example": qsTr("ör. bu uygulama nasıl kullanılır?"),
                 "details": Object.assign({ "language": Qt.locale().name }, app) }
    }

    // Choosing an app for a place on the home screen: the tile it replaces.
    property var replaced: null
    property int slot: -1

    // The working installed apps, in the shape of an apps.json entry.
    readonly property var installedTiles: appRegistry.apps.filter((c) => !c.broken).map((c) => tileFor(c))

    function tileFor(c) {
        return { "id": "app:" + c.id, "title": c.name, "iconPath": c.iconPath, "color": c.accent || Theme.accent,
                 "subtitle": c.broken ? qsTr("bozuk: %1").arg(c.broken) : c.version,
                 "command": c.broken ? "" : appRegistry.commandFor(c.id), "community": true,
                 "badge": c.developer ? qsTr("geliştirici") : qsTr("topluluk"),
                 "registryId": c.id, "broken": !!c.broken, "developer": c.developer === true }
    }
    // Built-in apps take their colour from the theme, installed ones bring their own.
    function toneOf(tile) { return tile.community ? tile.color : Theme.appColor(tile.id) }
    function titleOf(tile) { return tile.community ? tile.title : qsTranslate("apps", tile.title || "") }
    function onHome(tile) { return root.homeIds.includes(tile.id) }
    function startChoosing(place, tile) {
        section = 0
        slot = place
        replaced = tile
        // Start at the first app that is not on the home screen yet.
        grid.currentIndex = Math.max(0, allTiles.findIndex((t) => !onHome(t)))
    }
    function refreshApps() { appRegistry.refresh() }

    readonly property var tabs: root.replaced ? [] : [
        { "title": qsTr("Tümü") },
        //: Tab: the apps the user installed
        { "title": qsTr("Yüklenenler") }
    ]
    readonly property var items: root.section === 0 ? root.allTiles
        : appRegistry.apps.map((c) => tileFor(c)).concat(root.allTiles.filter((t) => !!t.storePackage))
    readonly property var current: grid.currentIndex >= 0 && grid.currentIndex < items.length ? items[grid.currentIndex] : null
    readonly property var hints: {
        if (root.replaced)
            return [{ "key": "✛", "label": qsTr("Seç") }, { "key": "A", "label": qsTr("Ana ekrana koy") },
                    { "key": "B", "label": qsTr("Vazgeç") }]
        const install = { "key": "X", "label": qsTr("Paket kur") }
        const trailing = { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
        if (root.items.length === 0)
            return [install, trailing]
        return [{ "key": "A", "label": qsTr("Aç") }, { "key": "Y", "label": qsTr("Ana ekrana koy") }, install,
                { "key": "START", "label": qsTr("Menü") }, trailing]
    }
    readonly property string statusText: qsTr("%n uygulama", "", root.allTiles.length)

    function setSection(i) { if (root.replaced) return; section = (i + tabs.length) % tabs.length; grid.currentIndex = 0 }
    function prevSection() { setSection(section - 1) }
    function nextSection() { setSection(section + 1) }
    function openMenu() {
        if (root.replaced || !root.current || install.visible || removeAsk.visible) return
        menu.title = root.titleOf(root.current)
        menu.open()
    }
    function back() {
        if (menu.opened) { menu.close(); return true }
        if (root.replaced) { root.replaced = null; root.homeRequested(); return true }
        if (install.visible) { install.close(); return true }
        if (removeAsk.visible) { removeAsk.visible = false; return true }
        return false
    }
    function open(item) {
        if (!item || item.broken) return
        if (!root.replaced) { root.launchRequested(item); return }
        root.replaced = null
        root.chosen(root.slot, item)
    }

    onActiveChanged: {
        if (active) { appRegistry.refresh(); grid.forceActiveFocus() }
        else replaced = null
    }
    onActiveFocusChanged: if (activeFocus && !install.visible) grid.forceActiveFocus()

    AppRegistry { id: appRegistry }

    Rectangle { anchors.fill: parent; color: Theme.bg }

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "apps"
        title: root.replaced ? qsTr("%1 yerine…").arg(root.titleOf(root.replaced)) : qsTr("Uygulamalar")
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
                border.color: sel ? root.toneOf(parent.modelData) : Theme.border
                Rectangle {
                    anchors.fill: parent
                    radius: 10
                    visible: parent.parent.modelData.developer === true
                    color: "transparent"
                    border.color: Theme.muted
                    opacity: 0.6
                }
                KIcon {
                    visible: !parent.parent.modelData.iconPath
                    anchors { left: parent.left; top: parent.top; margins: 12 }
                    name: parent.parent.modelData.icon || "grid"
                    color: root.toneOf(parent.parent.modelData)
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
                    visible: root.onHome(parent.parent.modelData) || !!parent.parent.modelData.badge
                    anchors { right: parent.right; top: parent.top; margins: 8 }
                    height: 18; width: badge.implicitWidth + 12; radius: 4
                    color: Theme.keycap
                    Text { id: badge; anchors.centerIn: parent; text: root.onHome(parent.parent.parent.modelData) ? qsTr("ana ekranda") : (parent.parent.parent.modelData.badge || "")
                           color: Theme.textSoft; font { family: Theme.mono; pixelSize: 10 } }
                }
                Column {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12 }
                    spacing: 2
                    Text { width: parent.width; text: root.titleOf(parent.parent.parent.modelData)
                           elide: Text.ElideRight; color: Theme.text; font { family: Theme.mono; pixelSize: 13; weight: Font.Bold } }
                    Text { width: parent.width; text: root.subtitleOf(parent.parent.parent.modelData); elide: Text.ElideRight
                           color: Theme.muted; font { family: Theme.mono; pixelSize: 10 } }
                }
                TapHandler { onTapped: { grid.currentIndex = parent.parent.index; root.open(parent.parent.modelData) } }
            }
        }
        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_A || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                root.open(root.current)
            } else if (event.key === Qt.Key_X) {
                if (!root.replaced) install.open()
            } else if (event.key === Qt.Key_Y) {
                if (root.current && !root.current.broken && !root.replaced) root.placeRequested(root.current)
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
            text: qsTr("İndirdiğin .kpk paketini X ile kur.\nKurduğun uygulamayı Y ile ana ekrana koyabilirsin.")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 12 }
        }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
        exits: !install.visible && !removeAsk.visible
    }

    InstallSheet {
        id: install
        anchors.fill: parent
        registry: appRegistry
        onClosed: grid.forceActiveFocus()
    }

    KActionSheet {
        id: menu
        anchors.fill: parent
        kind: "apps"
        model: [
            { "label": qsTr("Aç"), "icon": "▶", "enabled": !!root.current && !root.current.broken },
            { "label": qsTr("Ana ekrana koy"), "icon": "home", "enabled": !!root.current && !root.current.broken },
            { "label": qsTr("Kaldır"), "icon": "trash", "danger": true,
              "enabled": !!root.current && root.current.community === true },
            { "label": qsTr("Kâtip'e sor"), "icon": "pen", "enabled": !!root.assistantTopic }
        ]
        onTriggered: (index) => {
            const tile = root.current
            menu.close()
            if (index === 0) root.open(tile)
            else if (index === 1) root.placeRequested(tile)
            else if (index === 3) root.assistantRequested()
            else if (tile.storePackage) root.storePageRequested(tile.storePackage)    // removed there
            else removeAsk.visible = true
        }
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
                appRegistry.remove(root.current.registryId)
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
                Text { text: qsTr("%1 kaldırılsın mı?").arg(root.current ? root.titleOf(root.current) : ""); color: Theme.text
                       font { family: Theme.mono; pixelSize: 14; weight: Font.Bold } }
                Text { text: qsTr("Uygulama ve kaydettiği veriler silinir."); color: Theme.textSoft
                       font { family: Theme.mono; pixelSize: 11 } }
                Text { text: qsTr("A Kaldır    B Vazgeç"); color: Theme.danger; font { family: Theme.mono; pixelSize: 12; weight: Font.Bold } }
            }
        }
    }
}
