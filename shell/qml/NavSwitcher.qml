import QtQuick
import QtQuick.Layouts
import Konsolos.Common

// Switch panel: the last opened apps, the tabs of the selected app, key bar at the bottom.
Item {
    id: root

    property bool open: false
    property var host: null
    property string currentAppId: "home"
    property int selectedApp: 0
    property var apps: []    // the newest first
    property VolumeControl volume
    property bool tabMode: false
    property int selectedTab: 0

    // tabIndex < 0 means no tab was chosen (only the app opens).
    signal activated(string id, int tabIndex)
    signal closeRequested(string id)

    visible: open
    z: 25

    readonly property var entry: (selectedApp >= 0 && selectedApp < apps.length) ? apps[selectedApp] : null
    readonly property var tabs: (entry && entry.tabs) ? entry.tabs : []
    readonly property color appColor: entry ? Theme.appColor(entry.id) : Theme.accent
    readonly property color appTint: entry ? Theme.appTint(entry.id) : Theme.panelActive

    onOpenChanged: {
        if (!open) {
            tabMode = false
            selectedTab = 0
            return
        }
        tabMode = false
        selectedTab = 0
        selectedApp = defaultIndex()
    }

    // The app before the current one, so that SELECT and A go back and forth between two.
    function defaultIndex() {
        const i = root.apps.findIndex((app) => app.id !== root.currentAppId)
        return Math.max(0, i)
    }

    // Apps with a window of their own can be closed with X; the built-in ones stay loaded.
    property var windowCounts: ({})
    // The selected one or, if that cannot be closed, the one in front.
    readonly property var closeTarget: [root.entry, root.apps.find((app) => app.id === root.currentAppId)]
        .find((app) => !!app && (root.windowCounts[app.id] || 0) > 0) || null

    function closeSelected() {
        if (!root.closeTarget)
            return
        const id = root.closeTarget.id
        closePanel()
        root.closeRequested(id)
    }

    // L and R while the panel is open.
    function changeVolume(percent) {
        root.volume.setPercent(root.volume.percent + percent)
    }

    function openPanel() {
        root.volume.refresh()
        open = true
    }

    function closePanel() {
        open = false
        tabMode = false
    }

    function step(dir) {
        if (!open)
            return
        const n = root.apps.length
        if (n === 0)
            return
        selectedApp = (selectedApp + dir + n) % n
        tabMode = false
        selectedTab = 0
    }

    function down() {
        if (!open)
            return
        if (tabMode) {
            if (root.tabs.length > 1)
                selectedTab = (selectedTab + 1) % root.tabs.length
            return
        }
        if (root.tabs.length > 0) {
            tabMode = true
            selectedTab = 0
        }
    }

    function up() {
        if (!open)
            return
        tabMode = false
    }

    function activate() {
        if (!open)
            return
        const id = root.entry ? root.entry.id : ""
        const tab = root.tabMode ? root.selectedTab : -1
        closePanel()
        if (id.length > 0)
            root.activated(id, tab)
    }

    function activateAt(index) {
        if (index < 0 || index >= root.apps.length)
            return
        selectedApp = index
        tabMode = false
        activate()
    }

    function lastLabel() {
        if (!root.host)
            //: Switch panel: there is no previous app
            return qsTr("son: —")
        root.host.history
        const id = root.host.lastAppId(root.currentAppId)
        const map = id === "home" ? root.host.appById(id) : root.apps.find((app) => app.id === id)
        const title = map && map.title ? map.title : ""
        return qsTr("son: %1").arg(title.length > 0 ? title : "—")
    }

    function iconName(id) {
        switch (id) {
        case "home": return "home"
        case "terminal": return "terminal"
        case "ssh": return "server"
        case "files": return "folder"
        case "system": return "activity"
        case "network": return "wifi"
        case "console": return "gamepad"
        case "media": return "music"
        case "pins": return "chip"
        case "store": return "store"
        case "settings": return "sliders"
        case "apps": return "grid"
        default: return "terminal"
        }
    }

    function iconColor(id) {
        return id === "home" ? Theme.text : Theme.appColor(id)
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: hintBar.top }
        color: Theme.scrim
        MouseArea {
            anchors.fill: parent
            onClicked: root.closePanel()
        }
    }

    Rectangle {
        id: panel
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            leftMargin: 8
            rightMargin: 8
            topMargin: 14
        }
        radius: Theme.radius
        color: Theme.sheetBg
        border.width: 1
        border.color: Theme.border
        implicitHeight: content.implicitHeight + 24
        height: implicitHeight

        ColumnLayout {
            id: content
            anchors {
                left: parent.left
                right: parent.right
                top: parent.top
                leftMargin: 8
                rightMargin: 8
                topMargin: 12
            }
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Text {
                    text: qsTr("Geçiş")
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 14; bold: true }
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("SELECT bırak = seçili uygulamaya geç")
                    color: Theme.muted
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11 }
                }
                Text {
                    text: root.lastLabel()
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.topMargin: 14
                Layout.bottomMargin: 14
                visible: root.apps.length === 0
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Henüz açılan uygulama yok")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 12 }
            }

            Grid {
                id: tiles
                Layout.fillWidth: true
                visible: root.apps.length > 0
                columns: 5
                spacing: 8

                Repeater {
                    model: root.apps
                    delegate: Rectangle {
                        id: tile
                        required property var modelData
                        required property int index
                        readonly property bool currentTile: root.selectedApp === tile.index

                        width: (tiles.width - (tiles.columns - 1) * tiles.spacing) / tiles.columns
                        height: 80
                        radius: 12
                        color: tile.currentTile ? Theme.appTint(tile.modelData.id) : Theme.panel
                        border.width: 2
                        border.color: tile.currentTile ? Theme.appColor(tile.modelData.id) : Theme.border

                        Text {
                            anchors { left: parent.left; top: parent.top; leftMargin: 7; topMargin: 5 }
                            text: tile.index + 1
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 10 }
                        }

                        Column {
                            anchors.centerIn: parent
                            width: parent.width - 12
                            spacing: 4

                            AppIcon {
                                anchors.horizontalCenter: parent.horizontalCenter
                                visible: !tile.modelData.iconPath
                                name: root.iconName(tile.modelData.id)
                                color: root.iconColor(tile.modelData.id)
                                size: 26
                            }
                            Image {    // an installed app brings its own picture
                                anchors.horizontalCenter: parent.horizontalCenter
                                visible: !!tile.modelData.iconPath
                                width: 26; height: 26
                                sourceSize: Qt.size(52, 52)
                                source: tile.modelData.iconPath ? "file://" + tile.modelData.iconPath : ""
                            }
                            Text {
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                                text: tile.modelData.title
                                color: Theme.text
                                font { family: Theme.mono; pixelSize: 12; bold: true }
                            }
                            Text {
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                text: tile.modelData.status || tile.modelData.subtitle || ""
                                color: Theme.muted
                                elide: Text.ElideRight
                                font { family: Theme.mono; pixelSize: 10 }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.activateAt(tile.index)
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                visible: root.tabs.length > 0

                Text {
                    Layout.fillWidth: true
                    Layout.leftMargin: 8
                    Layout.bottomMargin: 2
                    text: qsTr("%1 SEKMELERİ · ↓ ile in")
                              .arg((root.entry && root.entry.title ? root.entry.title : "").toLocaleUpperCase())
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.6 }
                }

                KRowFlick {
                    Layout.fillWidth: true
                    // What the title, the apps and the key hints leave free
                    Layout.preferredHeight: Math.min(tabColumn.implicitHeight, root.height - 212)
                    tail: 0
                    column: tabColumn
                    rows: tabRepeater
                    current: Math.max(0, root.selectedTab)

                    Column {
                        id: tabColumn
                        width: parent.width
                        spacing: 3

                        Repeater {
                            id: tabRepeater
                            model: root.tabs
                            delegate: Rectangle {
                                id: tabRow
                                required property var modelData
                                required property int index
                                readonly property bool currentTab: root.tabMode && root.selectedTab === tabRow.index

                                width: tabColumn.width
                                height: 36
                                radius: 8
                                color: tabRow.currentTab ? root.appTint : "transparent"
                                border.width: 2
                                border.color: tabRow.currentTab ? root.appColor : "transparent"

                                RowLayout {
                                    anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                    spacing: 10

                                    Text {
                                        text: tabRow.index + 1
                                        color: root.appColor
                                        font { family: Theme.mono; pixelSize: 12; bold: true }
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: tabRow.modelData.title
                                        color: Theme.text
                                        elide: Text.ElideRight
                                        font { family: Theme.mono; pixelSize: 12 }
                                    }
                                    Text {
                                        text: tabRow.modelData.time
                                        color: Theme.muted
                                        font { family: Theme.mono; pixelSize: 11 }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: [
            { key: "◀ ▶", label: qsTr("Uygulama") },
            { key: "↓", label: qsTr("Sekme") },
            { key: "A", label: qsTr("Aç") },
            { key: "B", label: qsTr("Kapat") },
            { key: "X", label: root.closeTarget ? qsTr("Kapat: %1").arg(root.closeTarget.title || "") : "" },
            { key: "START", label: root.closeTarget ? "" : qsTr("Ana ekran") },
            { key: "L/R", label: root.volume.available ? qsTr("Ses %%1").arg(root.volume.percent) : "", trailing: true }
        ].filter((hint) => hint.label.length > 0)
    }
}
