import QtQuick
import Konsolos.Common

// The home screen: title, system badges and the six apps the user chose (3x2).
// The other apps are on the Apps screen; Y changes what stands here.
FocusScope {
    id: root
    property SystemInfo info
    property var apps: []
    // A tile waiting for its place: the next chosen tile makes room for it.
    property var placing: null
    readonly property bool moving: !!placing && apps.some((app) => app.id === placing.id)
    readonly property string placingTitle: placing ? titleOf(placing) : ""

    property var host: null           // AppHost: states of the in-process apps
    property var windowCounts: ({})   // apps.json id -> number of open windows
    property var crashed: ({})        // apps.json id -> true (crashed)
    signal launchRequested(var app)
    signal appsRequested()

    signal placeRequested(int slot, var app)
    signal replaceRequested(int slot, var app)

    function titleOf(app) { return app.community ? app.title : qsTranslate("apps", app.title || "") }
    function select(slot) { grid.currentIndex = slot }

    function startPlacing(app) {
        placing = app
        grid.currentIndex = Math.max(0, apps.findIndex((a) => a.id === app.id))
        grid.forceActiveFocus()
    }

    // B: true if there was something to leave.
    function back() {
        if (sheet.opened) { sheet.close(); return true }
        if (placing) { placing = null; return true }
        return false
    }

    function openTileMenu() {
        if (placing || grid.currentIndex < 0 || grid.currentIndex >= apps.length) return
        sheet.title = titleOf(apps[grid.currentIndex])
        sheet.open()
    }

    function activate(slot) {
        if (slot < 0 || slot >= apps.length) return
        grid.currentIndex = slot
        if (!placing) { launchRequested(apps[slot]); return }
        const app = placing
        placing = null
        placeRequested(slot, app)
        grid.currentIndex = slot
    }

    // The AppHost entry of the built-in app behind a tile id; null for an external app.
    function inProcessEntry(id) {
        if (!root.host)
            return null
        // Reading host.apps also refreshes the tiles' subtitles when a state changes.
        const list = root.host.apps
        if (!list || list.length === 0)
            return null
        let entry = root.host.appByKey(id)
        if (!entry || !entry.id)
            entry = root.host.appById(id)
        if (!entry || !entry.qmlUrl || entry.qmlUrl.length === 0)
            return null
        return entry
    }

    function subtitleFor(app) {
        //: Subtitle of an app tile: the app crashed
        if (crashed && crashed[app.id]) return qsTr("çöktü")
        if (app.community) return app.subtitle
        const entry = root.inProcessEntry(app.id)
        if (entry && entry.status !== undefined && entry.status !== null
                && entry.status.length > 0)
            return entry.status
        const n = windowCounts[app.id] || 0
        if (n > 0) return qsTr("%n pencere açık", "", n)
        if (!info) return app.subtitle ? qsTranslate("apps", app.subtitle) : ""
        switch (app.id) {
        case "files": return qsTr("~/ · %1 GB boş").arg(info.diskFreeGb.toFixed(0))
        case "network": return info.ipAddress || qsTr("bağlı değil")
        case "system": return qsTr("CPU %1°C · RAM %2").arg(info.cpuTemp.toFixed(0)).arg(qsTr("%%1").arg(info.ramPercent))
        default: return app.subtitle ? qsTranslate("apps", app.subtitle) : ""
        }
    }

    Item {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16; topMargin: 14 }
        height: 52

        Column {
            visible: !!root.placing
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 6
            Text {
                width: parent.width; elide: Text.ElideRight
                text: qsTr("%1 nereye gelsin?").arg(root.placingTitle)
                color: Theme.accent
                font { family: Theme.mono; pixelSize: 18; bold: true }
            }
            Text {
                width: parent.width; elide: Text.ElideRight
                text: root.moving ? qsTr("Seçtiğin kutuyla yer değiştirir.")
                                  : qsTr("Seçtiğin kutudaki uygulama Uygulamalar'a geçer.")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 12 }
            }
        }

        Column {
            visible: !root.placing
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            Row {
                spacing: 8
                Text {
                    text: root.info ? root.info.hostName : "konsolos"
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 22; bold: true; letterSpacing: -0.5 }
                }
                Text {
                    text: "~"
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 22 }
                }
            }
            Text {
                //: %1 = device model, %2 = uptime (e.g. "3 h 12 min")
                text: root.info ? qsTr("%1 · çalışma süresi %2").arg(root.info.model).arg(root.info.uptimeText) : ""
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 12 }
            }
        }

        Row {
            visible: !root.placing
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 8
            Repeater {
                model: root.info ? [qsTr("CPU %1°C").arg(root.info.cpuTemp.toFixed(0)),
                                    //: %1 = percentage, e.g. "62%"
                                    qsTr("RAM %1").arg(qsTr("%%1").arg(root.info.ramPercent)),
                                    qsTr("Disk %1").arg(qsTr("%%1").arg(root.info.diskPercent))] : []
                Rectangle {
                    required property string modelData
                    height: 28; width: chip.implicitWidth + 20; radius: 8
                    color: Theme.panel; border.color: Theme.border
                    Text {
                        id: chip
                        anchors.centerIn: parent
                        text: modelData
                        color: Theme.text
                        font { family: Theme.mono; pixelSize: 12 }
                    }
                }
            }
        }
    }

    GridView {
        id: grid
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom
                  leftMargin: 16; rightMargin: 4; topMargin: 14; bottomMargin: 2 }
        cellWidth: Math.floor(width / 3)
        cellHeight: Math.floor(height / 2)
        // interactive only turns off scrolling; keyNavigationEnabled, which the arrow keys
        // need, follows interactive by default.
        interactive: false
        keyNavigationEnabled: true
        focus: true
        keyNavigationWraps: true
        model: root.apps
        delegate: Item {
            required property var modelData
            required property int index
            width: grid.cellWidth; height: grid.cellHeight
            AppTile {
                anchors { fill: parent; rightMargin: 12; bottomMargin: 12 }
                number: index + 1
                title: root.titleOf(modelData)
                subtitle: root.subtitleFor(modelData)
                alert: !!(root.crashed && root.crashed[modelData.id])
                icon: modelData.icon || "grid"
                iconPath: modelData.iconPath || ""
                iconColor: modelData.community ? modelData.color : Theme.appColor(modelData.id)
                current: grid.currentIndex === index
                onActivated: root.activate(index)
                onHeld: { grid.currentIndex = index; root.openTileMenu() }
            }
        }
        // Attached Keys run before the view's own keyPressEvent:
        // digits are caught here, other keys are left to the view.
        Keys.onPressed: (event) => {
            if (event.modifiers !== Qt.NoModifier) {
                event.accepted = false
                return
            }
            const n = event.key - Qt.Key_1
            if (n >= 0 && n < root.apps.length)
                root.activate(n)
            else if (event.key === Qt.Key_X && !root.placing)
                root.appsRequested()
            else if (event.key === Qt.Key_Y)
                root.openTileMenu()
            else if (event.key === Qt.Key_Escape && root.placing)
                root.placing = null
            else
                event.accepted = false
        }
        Keys.onReturnPressed: root.activate(currentIndex)
        Keys.onEnterPressed: root.activate(currentIndex)
        Keys.onSpacePressed: root.activate(currentIndex)
    }

    KActionSheet {
        id: sheet
        anchors.fill: parent
        kind: "home"
        model: [
            { "label": qsTr("Yerine başka uygulama koy"), "icon": "grid" },
            { "label": qsTr("Yerini değiştir"), "icon": "⇄" }
        ]
        onTriggered: (index) => {
            const slot = grid.currentIndex
            const app = root.apps[slot]
            sheet.close()
            if (index === 0) root.replaceRequested(slot, app)
            else root.startPlacing(app)
        }
        onClosed: grid.forceActiveFocus()
    }
}
