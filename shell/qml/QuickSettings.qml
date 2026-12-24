import QtQuick
import Konsolos.Common
import Konsolos.Media
import Konsolos.Shell

// The quick settings opened with START on the home screen: device state, switches, the song
// that plays, volume and the power actions. Opens at the top of the screen.
FocusScope {
    id: root
    property SystemInfo info
    property var network: null           // QuickNetwork of the network module, when it is built in
    property bool consoleAvailable: false
    property bool open: false
    signal assistantRequested()
    signal consoleRequested()
    signal mediaRequested()
    signal lockRequested()
    signal screenOffRequested()
    signal logoutRequested()
    signal powerOffRequested()
    signal rebootRequested()

    property VolumeControl volume

    // The control under the cursor, by id; the rows are what up and down move between.
    property string current: "volume"
    readonly property var rows: [
        ["wifi", "bluetooth"],
        ["assistant", "console"],
        ["media"],
        ["volume"],
        ["lock", "screen", "logout", "reboot", "power"]
    ].map(row => row.filter(id => root.usable(id))).filter(row => row.length > 0)

    readonly property bool songShown: MediaStatus.hasSong
    readonly property bool batteryKnown: root.info !== null && root.info.batteryPercent >= 0

    function usable(id) {
        switch (id) {
        case "wifi": return root.network !== null && root.network.wifiAvailable
        case "bluetooth": return root.network !== null && root.network.bluetoothAvailable
        case "console": return root.consoleAvailable
        case "media": return root.songShown
        case "volume": return root.volume.available
        }
        return true
    }

    function place() {
        for (let r = 0; r < root.rows.length; ++r) {
            const c = root.rows[r].indexOf(root.current)
            if (c >= 0) return { row: r, column: c }
        }
        return { row: root.rows.length - 1, column: 0 }
    }

    function moveRow(delta) {
        const at = root.place()
        const row = Math.max(0, Math.min(root.rows.length - 1, at.row + delta))
        if (row === at.row) return
        // Keeps the side: the last of two tiles leads to the last of five buttons.
        const from = root.rows[at.row].length - 1
        const to = root.rows[row].length - 1
        root.current = root.rows[row][from > 0 ? Math.round(at.column * to / from) : 0]
    }

    function moveColumn(delta) {
        if (root.current === "volume") {
            root.volume.setPercent(root.volume.percent + delta * 5)
            return
        }
        if (root.current === "media") {
            delta > 0 ? MediaStatus.next() : MediaStatus.previous()
            return
        }
        const at = root.place()
        const row = root.rows[at.row]
        root.current = row[Math.max(0, Math.min(row.length - 1, at.column + delta))]
    }

    function activate(id) {
        root.current = id
        switch (id) {
        case "wifi": root.network.toggleWifi(); break
        case "bluetooth": root.network.toggleBluetooth(); break
        case "assistant": root.assistantRequested(); break
        case "console": root.consoleRequested(); break
        case "media": MediaStatus.togglePause(); break
        case "volume": root.volume.toggleMute(); break
        case "lock": root.lockRequested(); break
        case "screen": root.screenOffRequested(); break
        case "logout": root.logoutRequested(); break
        case "reboot": root.rebootRequested(); break
        case "power": root.powerOffRequested(); break
        }
    }

    visible: panel.y > -panel.height
    onOpenChanged: {
        if (!root.open) return
        root.volume.refresh()
        root.current = root.volume.available ? "volume" : "lock"
    }
    onRowsChanged: if (!root.usable(root.current)) root.current = root.volume.available ? "volume" : "lock"

    Keys.onPressed: (event) => {
        switch (event.key) {
        case Qt.Key_Escape: root.open = false; break
        case Qt.Key_Up: root.moveRow(-1); break
        case Qt.Key_Down: root.moveRow(1); break
        case Qt.Key_Left: root.moveColumn(-1); break
        case Qt.Key_Right: root.moveColumn(1); break
        case Qt.Key_Return:
        case Qt.Key_Enter: if (!event.isAutoRepeat) root.activate(root.current); break
        default: return
        }
        event.accepted = true
    }

    // The clock of the panel's title line
    Timer {
        interval: 5000
        repeat: true
        triggeredOnStart: true
        running: root.open
        onTriggered: clock.text = Qt.locale().toString(new Date(), "ddd d MMM · HH:mm")
    }

    Rectangle {
        anchors.fill: parent
        color: "#000000"
        opacity: root.open ? 0.6 : 0
        Behavior on opacity { NumberAnimation { duration: 150 } }
        MouseArea { anchors.fill: parent; enabled: root.open; onClicked: root.open = false }
    }

    component Tile: Rectangle {
        id: tile
        property string name
        property string icon
        property string title
        property string detail
        property bool on: false
        property color tint: Theme.accent
        readonly property bool here: root.current === tile.name

        width: 176
        height: 64
        radius: 10
        opacity: root.usable(tile.name) ? 1 : 0.45
        color: tile.here || tile.on ? Theme.accentTint : Theme.panel
        border.width: 2
        border.color: tile.here ? Theme.accent : Theme.border

        KIcon {
            id: tileIcon
            anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
            name: tile.icon
            size: 20
            color: tile.on ? Theme.accent : tile.tint
        }
        Column {
            anchors { left: tileIcon.right; leftMargin: 12; right: parent.right; rightMargin: 8
                      verticalCenter: parent.verticalCenter }
            spacing: 2
            Text {
                width: parent.width
                elide: Text.ElideRight
                text: tile.title
                color: Theme.text
                font { family: Theme.mono; pixelSize: 14; bold: true }
            }
            Text {
                width: parent.width
                elide: Text.ElideRight
                text: tile.detail
                color: tile.on ? Theme.accent : Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }
        MouseArea {
            anchors.fill: parent
            enabled: root.usable(tile.name)
            onClicked: root.activate(tile.name)
        }
    }

    Rectangle {
        id: panel
        width: parent.width
        height: 334 + (root.songShown ? mediaRow.height + 10 : 0)
        y: root.open ? -radius : -height
        Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        radius: 14
        color: Theme.bar
        border.color: Theme.divider

        // Taps between the controls do not close the panel.
        MouseArea { anchors.fill: parent }

        Item {
            anchors { fill: parent; topMargin: panel.radius; leftMargin: 16; rightMargin: 16 }

            Text {
                id: heading
                anchors { left: parent.left; top: parent.top; topMargin: 6 }
                text: qsTr("Hızlı ayarlar")
                color: Theme.accent
                font { family: Theme.mono; pixelSize: 12; bold: true }
            }
            Text {
                id: clock
                anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: heading.verticalCenter }
                color: Theme.text
                font { family: Theme.mono; pixelSize: 12 }
            }
            Text {
                anchors { right: parent.right; verticalCenter: heading.verticalCenter }
                text: root.info && root.info.ipAddress ? root.info.ipAddress : qsTr("bağlı değil")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 12 }
            }

            // Battery; on devices that do not report one, the state of the device instead.
            Rectangle {
                id: stateCard
                anchors { left: parent.left; top: parent.top; topMargin: 32 }
                width: parent.width - 2 * 176 - 2 * 8
                height: 136
                radius: 10
                color: Theme.panel
                border { width: 2; color: Theme.border }

                Column {
                    visible: root.batteryKnown
                    anchors { fill: parent; margins: 14 }
                    spacing: 8
                    Text {
                        text: root.batteryKnown && root.info.charging ? qsTr("Pil · şarjda") : qsTr("Pil · şarjda değil")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 12 }
                    }
                    Text {
                        text: root.batteryKnown ? qsTr("%%1").arg(root.info.batteryPercent) : ""
                        color: Theme.text
                        font { family: Theme.mono; pixelSize: 38; bold: true }
                    }
                    Rectangle {
                        width: parent.width
                        height: 8
                        radius: 4
                        color: Theme.keycap
                        Rectangle {
                            width: parent.width * (root.batteryKnown ? root.info.batteryPercent : 0) / 100
                            height: parent.height
                            radius: 4
                            color: root.batteryKnown && root.info.batteryPercent <= 20 ? Theme.danger : Theme.ok
                        }
                    }
                }

                Column {
                    visible: !root.batteryKnown
                    anchors { left: parent.left; right: parent.right; margins: 14; verticalCenter: parent.verticalCenter }
                    spacing: 9
                    Repeater {
                        model: root.info ? [
                            [qsTr("CPU"), root.info.cpuTemp.toFixed(0) + "°C"],
                            [qsTr("RAM"), qsTr("%%1").arg(root.info.ramPercent)],
                            [qsTr("Disk"), qsTr("%1 GB boş").arg(root.info.diskFreeGb.toFixed(1))],
                            [qsTr("Açık"), root.info.uptimeText]
                        ] : []
                        Item {
                            required property var modelData
                            width: parent.width
                            height: 18
                            Text {
                                anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                                text: parent.modelData[0]
                                color: Theme.muted
                                font { family: Theme.mono; pixelSize: 12 }
                            }
                            Text {
                                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                                text: parent.modelData[1]
                                color: Theme.text
                                font { family: Theme.mono; pixelSize: 13; bold: true }
                            }
                        }
                    }
                }
            }

            Grid {
                anchors { right: parent.right; top: stateCard.top }
                columns: 2
                spacing: 8

                Tile {
                    name: "wifi"; icon: "wifi"; title: qsTr("Wi-Fi")
                    on: root.usable("wifi") && root.network.wifiOn
                    detail: !root.usable("wifi") ? qsTr("yok")
                          : !on ? qsTr("kapalı")
                          : root.network.wifiName.length > 0 ? root.network.wifiName : qsTr("bağlı değil")
                }
                Tile {
                    name: "bluetooth"; icon: "bluetooth"; title: qsTr("Bluetooth")
                    on: root.usable("bluetooth") && root.network.bluetoothOn
                    detail: !root.usable("bluetooth") ? qsTr("yok")
                          : !on ? qsTr("kapalı")
                          : root.network.bluetoothDevice.length > 0 ? root.network.bluetoothDevice : qsTr("açık")
                }
                Tile {
                    name: "assistant"; icon: "pen"; title: qsTr("Kâtip"); tint: Theme.pink
                    detail: qsTr("bir şey sor")
                }
                Tile {
                    name: "console"; icon: "gamepad"; title: qsTr("Konsol"); tint: Theme.danger
                    detail: qsTr("oyunlara geç")
                }
            }

            // What Kadran plays. Tapping the name opens Kadran.
            Rectangle {
                id: mediaRow
                readonly property bool here: root.current === "media"
                anchors { left: parent.left; right: parent.right; top: stateCard.bottom; topMargin: 10 }
                visible: root.songShown
                height: 56
                radius: 10
                color: mediaRow.here ? Theme.accentTint : Theme.panel
                border { width: 2; color: mediaRow.here ? Theme.accent : Theme.border }

                KIcon {
                    id: mediaIcon
                    anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
                    name: "music"
                    size: 18
                    color: Theme.appColor("media")
                }
                Column {
                    anchors { left: mediaIcon.right; leftMargin: 12; right: transport.left; rightMargin: 12
                              verticalCenter: parent.verticalCenter }
                    spacing: 2
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        text: MediaStatus.songTitle
                        textFormat: Text.PlainText
                        color: Theme.text
                        font { family: Theme.mono; pixelSize: 14; bold: true }
                    }
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        text: [MediaStatus.songArtist, MediaStatus.musicPlaying ? qsTr("çalıyor") : qsTr("duraklatıldı")]
                                  .filter((s) => s.length > 0).join(" · ")
                        textFormat: Text.PlainText
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                }
                MouseArea { anchors.fill: parent; onClicked: root.mediaRequested() }
                Row {
                    id: transport
                    anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    spacing: 2
                    Repeater {
                        model: ["prev", MediaStatus.musicPlaying ? "pause" : "play", "next"]
                        Item {
                            id: transportButton
                            required property string modelData
                            required property int index
                            visible: index === 1 || MediaStatus.canSkip
                            width: 40
                            height: 40
                            MediaGlyph {
                                anchors.centerIn: parent
                                name: transportButton.modelData
                                size: transportButton.index === 1 ? 18 : 14
                                color: transportButton.index === 1 ? Theme.accent : Theme.textSoft
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: transportButton.index === 0 ? MediaStatus.previous()
                                         : transportButton.index === 1 ? MediaStatus.togglePause() : MediaStatus.next()
                            }
                        }
                    }
                }
            }

            Rectangle {
                id: volumeRow
                anchors { left: parent.left; right: parent.right
                          top: root.songShown ? mediaRow.bottom : stateCard.bottom; topMargin: 10 }
                height: 56
                radius: 10
                opacity: root.volume.available ? 1 : 0.45
                color: root.current === "volume" ? Theme.accentTint : Theme.panel
                border { width: 2; color: root.current === "volume" ? Theme.accent : Theme.border }

                KIcon {
                    id: volumeIcon
                    anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
                    name: root.volume.muted ? "volume-off" : "volume"
                    size: 18
                    color: root.volume.muted ? Theme.muted : Theme.accent
                }
                Text {
                    id: volumeLabel
                    anchors { left: volumeIcon.right; leftMargin: 12; verticalCenter: parent.verticalCenter }
                    text: qsTr("Ses")
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 14; bold: true }
                }
                Item {
                    id: track
                    anchors { left: volumeLabel.right; leftMargin: 20; right: volumeText.left; rightMargin: 16
                              verticalCenter: parent.verticalCenter }
                    height: 40
                    readonly property real part: root.volume.available ? root.volume.percent / 100 : 0
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width; height: 6; radius: 3
                        color: Theme.keycap
                    }
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width * track.part; height: 6; radius: 3
                        color: root.volume.muted ? Theme.muted : Theme.accent
                    }
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        x: (parent.width - width) * track.part
                        width: 14; height: 14; radius: 7
                        color: root.volume.muted ? Theme.muted : Theme.accent
                    }
                    MouseArea {
                        anchors.fill: parent
                        enabled: root.volume.available
                        preventStealing: true
                        function set(x) {
                            root.current = "volume"
                            root.volume.setPercent(Math.round(Math.max(0, Math.min(1, x / width)) * 100))
                        }
                        onPressed: (mouse) => set(mouse.x)
                        onPositionChanged: (mouse) => set(mouse.x)
                    }
                }
                Text {
                    id: volumeText
                    anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                    width: 52
                    horizontalAlignment: Text.AlignRight
                    text: !root.volume.available ? "—" : root.volume.muted ? qsTr("sessiz") : qsTr("%%1").arg(root.volume.percent)
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 13; bold: true }
                }
            }

            Row {
                id: actions
                anchors { left: parent.left; right: parent.right; top: volumeRow.bottom; topMargin: 10 }
                spacing: 8
                Repeater {
                    model: [
                        //: Lock the screen
                        { name: "lock", icon: "lock", label: qsTr("Kilitle") },
                        { name: "screen", icon: "eye", label: qsTr("Ekranı kapat") },
                        { name: "logout", icon: "logout", label: qsTr("Oturumu kapat") },
                        { name: "reboot", icon: "refresh", label: qsTr("Yeniden başlat") },
                        //: Shut the device down (power)
                        { name: "power", icon: "power", label: qsTr("Kapat") }
                    ]
                    Rectangle {
                        id: button
                        required property var modelData
                        readonly property bool here: root.current === modelData.name
                        readonly property bool power: modelData.name === "power"
                        width: (actions.width - 4 * actions.spacing) / 5
                        height: 60
                        radius: 10
                        color: button.power ? Theme.dangerTint : button.here ? Theme.accentTint : Theme.panel
                        border.width: 2
                        border.color: button.here ? (button.power ? Theme.danger : Theme.accent) : Theme.border
                        KIcon {
                            anchors { top: parent.top; topMargin: 10; horizontalCenter: parent.horizontalCenter }
                            name: button.modelData.icon
                            size: 18
                            color: button.power ? Theme.danger : button.here ? Theme.accent : Theme.textSoft
                        }
                        Text {
                            anchors { bottom: parent.bottom; bottomMargin: 9; horizontalCenter: parent.horizontalCenter }
                            width: parent.width - 8
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            text: button.modelData.label
                            color: button.power ? Theme.danger : Theme.text
                            font { family: Theme.mono; pixelSize: 11; bold: true }
                        }
                        MouseArea { anchors.fill: parent; onClicked: root.activate(button.modelData.name) }
                    }
                }
            }
        }
    }

    KHintBar {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        visible: root.open
        model: [
            { key: "✛", label: qsTr("Seç") },
            { key: "A", label: root.current === "volume" ? (root.volume.muted ? qsTr("Sesi aç") : qsTr("Sustur"))
                             : root.current === "media" ? (MediaStatus.musicPlaying ? qsTr("Duraklat") : qsTr("Çal"))
                             : root.current === "wifi" || root.current === "bluetooth" ? qsTr("Aç/kapat")
                             : qsTr("Uygula") },
            { key: "B", label: qsTr("Geri") }
        ].concat(root.current === "volume" ? [{ key: "◀▶", label: qsTr("Ses") }]
               : root.current === "media" && MediaStatus.canSkip ? [{ key: "◀▶", label: qsTr("Parça") }] : [])
    }
}
