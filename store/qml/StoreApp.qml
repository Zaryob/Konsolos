import QtQuick
import Konsolos.Store
import Konsolos.System
import Konsolos.Common

// Root of Konsolos.Store: the apps and packages of Debian.
FocusScope {
    id: root

    property bool active: false
    property int section: 0          // discover, installed, updates
    property int zone: 0             // on the discover page: 0 categories, 1 list, 2 search field

    signal terminalRequested(string command)
    signal launchRequested(var app)
    signal assistantRequested()

    // What Katip looks at when it is opened here: the package on the screen. On the discover
    // page it finds words to search with instead.
    readonly property var assistantTopic: {
        if (root.section === 0 && !root.detailOpen)
            return { "kind": "search", "action": "search", "title": qsTr("Mağaza"), "screen": "Store screen",
                     "greeting": qsTr("Ne yapmak istediğinizi yazın; paketlerde arayacak sözü bulayım."),
                     "example": qsTr("ör. fotoğraf düzenlemek") }
        const name = root.detailOpen ? catalog.details.package
                                     : root.section === 1 && list.currentItem ? list.currentItem.packageName : ""
        return { "kind": "package", "subject": name, "title": name || qsTr("Mağaza"), "screen": "Store screen",
                 "example": name ? qsTr("ör. ne işe yarar?") : qsTr("ör. neden güncellenmiyor?") }
    }

    readonly property var tabs: [
        { "title": qsTr("Keşfet") },
        { "title": qsTr("Kurulu") },
        { "title": qsTr("Güncellemeler") }
    ]
    readonly property var categories: [
        //: Store category: terminal programs that suit the small screen
        { "id": "picks", "title": qsTr("Bu ekrana uygun"), "icon": "terminal" },
        { "id": "games", "title": qsTr("Oyunlar"), "icon": "gamepad" },
        { "id": "internet", "title": qsTr("İnternet"), "icon": "wifi" },
        { "id": "media", "title": qsTr("Müzik, video"), "icon": "music" },
        { "id": "office", "title": qsTr("Ofis"), "icon": "file" },
        { "id": "graphics", "title": qsTr("Grafik"), "icon": "pen" },
        { "id": "development", "title": qsTr("Geliştirme"), "icon": "terminal" },
        { "id": "education", "title": qsTr("Eğitim"), "icon": "chip" },
        { "id": "utilities", "title": qsTr("Araçlar"), "icon": "grid" },
        { "id": "system", "title": qsTr("Sistem"), "icon": "activity" }
    ]

    readonly property bool searching: root.section === 0 && searchInput.text.trim().length > 0
    readonly property bool detailOpen: catalog.details.package !== undefined
    readonly property string statusText: updates.packages.length > 0
        ? qsTr("%n güncelleme", "", updates.packages.length) : qsTr("uygulama kur")

    // For the Apps screen: what was installed from here, in the shape of an apps.json entry.
    readonly property var storeTiles: remembered.tiles.map((tile) => ({
        "id": "store:" + tile.package, "title": tile.name, "subtitle": tile.summary || "",
        "icon": "store", "iconPath": tile.iconPath || "", "color": Theme.appColor("store"),
        "command": tile.command, "terminal": tile.terminal === true,
        "community": true, "storePackage": tile.package
    }))

    readonly property var hints: {
        const swap = { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
        if (root.detailOpen)
            return detail.hints
        if (root.section === 2)
            return updatePage.hints
        const keys = [{ "key": "A", "label": qsTr("Aç") }]
        if (root.section === 0)
            keys.push({ "key": "X", "label": qsTr("Ara") })
        if (root.section === 0 && !catalog.complete && catalog.loaded)
            keys.push({ "key": "Y", "label": qsTr("Kataloğu indir") })
        keys.push({ "key": "L/R", "label": qsTr("Bölüm") })
        keys.push(swap)
        return keys
    }

    StoreCatalog {
        id: catalog
        view: root.section === 1 ? "installed" : root.searching ? "search"
                                                                : root.categories[sidebar.currentIndex].id
        onLoadingChanged: {
            if (catalog.loading)
                return
            list.currentIndex = 0
            if (root.pendingTile.length > 0) {
                root.remember(root.pendingTile)
                root.pendingTile = ""
            }
            if (root.pendingPage.length > 0) {
                root.openPackage(root.pendingPage)
                root.pendingPage = ""
            }
        }
        onViewChanged: list.currentIndex = 0
    }

    StoreTiles { id: remembered }
    UpdateList { id: updates }

    property string pendingTile: ""    // installed before the catalogue was read
    property string pendingPage: ""

    Connections {
        target: PackageJob
        function onFinished(action, packageName, ok) {
            updates.refresh()
            if (!ok)
                return
            if (action === "check" && catalog.loaded)
                catalog.reload()
            else
                catalog.refreshInstalled()
            if (action === "remove") {
                remembered.remove(packageName)
            } else if (action === "install") {
                if (catalog.loaded) {
                    root.remember(packageName)
                } else {
                    root.pendingTile = packageName
                    catalog.load()
                }
            }
        }
    }

    // Puts an installed app on the Apps screen, if it can be opened.
    function remember(packageName) {
        const info = catalog.launchInfo(packageName)
        if (!info.command)
            return
        const about = catalog.about(packageName)
        remembered.add({ "package": packageName, "name": about.name, "summary": about.summary,
                         "iconPath": about.iconPath, "command": info.command, "terminal": info.terminal })
    }

    function openPackage(packageName) {
        if (!catalog.loaded) {
            root.pendingPage = packageName
            catalog.load()
            return
        }
        catalog.openDetails(packageName)
        root.restoreFocus()
    }

    function startPackage(packageName) {
        const info = catalog.launchInfo(packageName)
        if (!info.command)
            return
        if (info.terminal)
            root.terminalRequested(info.command)
        else
            root.launchRequested({ "id": "store:" + packageName, "title": catalog.about(packageName).name,
                                   "command": info.command })
    }

    function restoreFocus() {
        if (root.detailOpen)
            detail.focusPage()
        else if (root.section === 2)
            updatePage.focusList()
        else if (root.section === 0 && root.zone === 0)
            sidebar.forceActiveFocus()
        else if (root.section === 0 && root.zone === 2)
            searchInput.forceActiveFocus()
        else
            list.forceActiveFocus()
    }

    function setZone(zone) {
        root.zone = zone
        root.restoreFocus()
    }

    function setSection(index) {
        const next = (index + root.tabs.length) % root.tabs.length
        if (next === root.section && !root.detailOpen)
            return
        catalog.closeDetails()
        root.section = next
        root.restoreFocus()
    }
    function prevSection() { root.setSection(root.section - 1) }
    function nextSection() { root.setSection(root.section + 1) }

    function closeDetail() {
        catalog.closeDetails()
        root.restoreFocus()
    }

    // Words from Katip.
    function searchFor(words) {
        root.setSection(0)
        searchInput.text = words
        catalog.query = words
        list.currentIndex = 0
        root.setZone(list.count > 0 ? 1 : 2)
    }

    function openMenu() { menu.open() }

    function clearSearch() {
        searchInput.text = ""
        root.setZone(0)
    }

    function back() {
        if (menu.opened) {
            menu.close()
            return true
        }
        if (root.detailOpen)
            return detail.back()
        if (root.section === 2)
            return updatePage.back()
        if (root.section === 0 && (root.searching || root.zone === 2)) {
            root.clearSearch()
            return true
        }
        return false
    }

    onActiveChanged: {
        if (!root.active)
            return
        catalog.load()
        updates.refresh()
        root.restoreFocus()
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            event.accepted = root.back()
        } else if (root.detailOpen || root.section === 2 || searchInput.activeFocus) {
            return
        } else if (root.section === 0 && (event.key === Qt.Key_X || event.key === Qt.Key_Slash)) {
            root.setZone(2)
            event.accepted = true
        } else if (root.section === 0 && event.key === Qt.Key_Y && catalog.loaded && !catalog.complete) {
            PackageJob.run("check")
            event.accepted = true
        }
    }

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "store"
        title: qsTr("Mağaza")
        icon: "store"
        tabs: root.tabs
        currentTab: root.section
        onTabClicked: (index) => root.setSection(index)

        trailing: Text {
            visible: root.section !== 2 && catalog.loaded
            text: list.count
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    Item {
        id: body
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }

        ListView {
            id: sidebar
            anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: 8 }
            width: 158
            visible: root.section === 0 && !root.detailOpen
            clip: true
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds
            model: root.categories

            Keys.onPressed: (event) => {
                if (event.key === Qt.Key_Right || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    if (list.count > 0)
                        root.setZone(1)
                    event.accepted = true
                }
            }

            delegate: Rectangle {
                id: entry
                required property var modelData
                required property int index
                readonly property bool chosen: ListView.isCurrentItem && !root.searching

                width: ListView.view.width
                height: 32
                radius: 8
                color: entry.chosen ? Theme.appTint("store") : "transparent"
                border.width: entry.chosen && sidebar.activeFocus ? 2 : 0
                border.color: Theme.appColor("store")

                KIcon {
                    id: entryIcon
                    anchors { left: parent.left; leftMargin: 9; verticalCenter: parent.verticalCenter }
                    name: entry.modelData.icon
                    color: entry.chosen ? Theme.appColor("store") : Theme.muted
                    size: 15
                }
                Text {
                    anchors { left: entryIcon.right; leftMargin: 8; right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                    text: entry.modelData.title
                    elide: Text.ElideRight
                    color: entry.chosen ? Theme.text : Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        searchInput.text = ""
                        sidebar.currentIndex = entry.index
                        root.setZone(0)
                    }
                }
            }
        }

        Rectangle {
            id: searchBox
            anchors { left: sidebar.right; right: parent.right; top: parent.top; margins: 8 }
            height: 34
            radius: 8
            visible: sidebar.visible
            color: searchInput.activeFocus ? Theme.appTint("store") : Theme.panel
            border.width: searchInput.activeFocus ? 2 : 1
            border.color: searchInput.activeFocus ? Theme.appColor("store") : Theme.border

            MouseArea {
                anchors.fill: parent
                onClicked: root.setZone(2)
            }
            TextInput {
                id: searchInput
                anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                color: Theme.text
                selectionColor: Theme.appColor("store")
                selectedTextColor: Theme.bg
                font { family: Theme.mono; pixelSize: 13 }
                onTextEdited: searchDelay.restart()
                // The arrow must not move the cursor of the page at the ends of the text.
                Keys.priority: Keys.AfterItem
                onTextChanged: if (text.length === 0) catalog.query = ""
                Keys.onPressed: (event) => {
                    if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
                        event.accepted = true
                    } else if (event.key === Qt.Key_Down || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        searchDelay.stop()
                        catalog.query = searchInput.text
                        if (list.count > 0)
                            root.setZone(1)
                        event.accepted = true
                    }
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: searchInput.text.length === 0
                    text: qsTr("Uygulama ya da paket ara")
                    color: Theme.muted
                    font: searchInput.font
                }
            }
            Timer {
                id: searchDelay
                interval: 180
                onTriggered: { catalog.query = searchInput.text; list.currentIndex = 0 }
            }
        }

        ListView {
            id: list
            anchors {
                left: root.section === 0 ? sidebar.right : parent.left; right: parent.right
                top: root.section === 0 ? searchBox.bottom : parent.top; bottom: parent.bottom
                margins: 8
            }
            visible: root.section !== 2 && !root.detailOpen
            clip: true
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds
            model: catalog

            delegate: StoreRow {
                id: row
                required property string packageName
                width: ListView.view.width
                selected: ListView.isCurrentItem && list.activeFocus
                onClicked: { list.currentIndex = row.index; root.zone = 1; root.openPackage(row.packageName) }
            }

            Keys.onPressed: (event) => {
                if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    if (list.currentItem)
                        root.openPackage(list.currentItem.packageName)
                } else if (event.key === Qt.Key_PageDown || event.key === Qt.Key_PageUp) {
                    const step = event.key === Qt.Key_PageDown ? 6 : -6
                    list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + step))
                } else if (root.section === 0 && event.key === Qt.Key_Left) {
                    root.setZone(root.searching ? 2 : 0)
                } else if (root.section === 0 && event.key === Qt.Key_Up && list.currentIndex <= 0) {
                    root.setZone(2)
                } else {
                    return
                }
                event.accepted = true
            }
        }

        Text {
            anchors { centerIn: list }
            width: list.width - 40
            visible: list.visible && list.count === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: catalog.loading ? qsTr("Katalog okunuyor…")
                : PackageJob.busy && PackageJob.action === "check" ? qsTr("Katalog indiriliyor…")
                : root.searching ? (searchInput.text.trim().length < 2 ? qsTr("En az iki harf yazın")
                                                                       : qsTr("Bir şey bulunamadı"))
                : !catalog.complete ? qsTr("Uygulama kataloğu bu cihazda yok. Y ile indirin.")
                : qsTr("Burada uygulama yok")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 12 }
        }

        UpdatePage {
            id: updatePage
            anchors.fill: parent
            visible: root.section === 2 && !root.detailOpen
            shown: visible && root.active
            kind: "store"
            updates: updates
        }

        DetailPage {
            id: detail
            anchors.fill: parent
            visible: root.detailOpen
            details: catalog.details
            onCloseRequested: root.closeDetail()
            onOpenRequested: root.startPackage(detail.packageName)
        }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
        exits: !root.searching
    }

    KActionSheet {
        id: menu
        anchors.fill: parent
        kind: "store"
        title: qsTr("Mağaza")
        model: [
            { "label": qsTr("Ara"), "icon": "search" },
            { "label": qsTr("Kâtip'e sor"), "icon": "pen" }
        ]
        onTriggered: (index) => {
            menu.close()
            if (index === 0) {
                root.setSection(0)
                root.setZone(2)
            } else {
                root.assistantRequested()
            }
        }
        onClosed: root.restoreFocus()
    }
}
