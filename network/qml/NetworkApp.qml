import QtQuick
import Konsolos.Network
import Konsolos.Common

// Root of Konsolos.Network; the shell calls openMenu/prevSection/nextSection/back.
FocusScope {
    id: root

    property bool active: false
    property int section: 0

    readonly property int sectionCount: 5

    signal terminalRequested(string command)
    signal assistantRequested()

    // What Katip looks at when it is opened here.
    readonly property var assistantTopic: ({ "kind": "network", "subject": "", "title": qsTr("Ağ"), "screen": "Network screen" })

    readonly property var tabs: [
        { "title": qsTr("Wi-Fi") },
        { "title": qsTr("Kablo") },
        { "title": qsTr("Bluetooth") },
        { "title": qsTr("VPN") },
        { "title": qsTr("Araçlar") }
    ]

    readonly property var hints: {
        var menuHint = { "key": "START", "label": qsTr("Menü"), "trailing": true }
        var swapHint = { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
        if (root.section === 0 && wifiPage.panelOpen && wifiPage.panel)
            return wifiPage.panel.hints
        if (root.section === 0) {
            return [
                { "key": "A", "label": qsTr("Bağlan") },
                { "key": "X", "label": qsTr("Unut") },
                { "key": "Y", "label": qsTr("Yeniden tara") },
                { "key": "L/R", "label": qsTr("Bölüm") },
                menuHint, swapHint
            ]
        }
        if (root.section === 2)
            return bluetoothPage.hints
        if (root.section === 4 && toolsPage.editing) {
            return [
                { "key": "Enter", "label": qsTr("Çalıştır") },
                { "key": "Esc", "label": qsTr("Yazmayı bitir") },
                swapHint
            ]
        }
        if (root.section === 4) {
            return [
                { "key": "✛", "label": qsTr("Seç") },
                { "key": "A", "label": toolsPage.targetSelected ? qsTr("Hedefi yaz") : qsTr("Çalıştır") },
                { "key": "Y", "label": qsTr("Terminale kopyala") },
                { "key": "L/R", "label": qsTr("Bölüm") },
                swapHint
            ]
        }
        return [
            { "key": "L/R", "label": qsTr("Bölüm") },
            menuHint, swapHint
        ]
    }

    property string statusText: {
        // Empty until the first list of devices has been read; the home screen uses its own text.
        if (!net.ready)
            return ""
        var info = net.activeInfo
        if (info && info.ssid !== undefined && String(info.ssid).length > 0)
            return String(info.ssid)
        return qsTr("bağlı değil")
    }

    NetworkState {
        id: net
        active: root.active
    }

    BluetoothState {
        id: bluetooth
        active: root.active && root.section === 2
        onChanged: bluetoothSwitch.checked = bluetooth.powered
        onMessage: (text, error) => { if (error) bluetoothSwitch.checked = bluetooth.powered }
    }

    TailscaleStatus { id: tailscale }

    onActiveChanged: {
        if (!root.active)
            return
        wifiSwitch.checked = net.wirelessEnabled
        if (root.section === 3 || root.section === 4)
            tailscale.refresh()
        root.restoreFocus()
    }

    onSectionChanged: {
        if (root.section === 3 || root.section === 4)
            tailscale.refresh()
        if (root.active)
            root.restoreFocus()
    }

    function restoreFocus() {
        if (!root.active)
            return
        if (root.section === 0)
            wifiPage.focusPage()
        else if (root.section === 1)
            kabloPage.focusPage()
        else if (root.section === 2)
            bluetoothPage.focusPage()
        else if (root.section === 3)
            vpnPage.focusPage()
        else
            toolsPage.focusPage()
    }

    function setSection(index) {
        if (bluetoothPage.dialogOpen)
            return
        var next = ((index % root.sectionCount) + root.sectionCount) % root.sectionCount
        if (next === root.section)
            return
        if (menu.opened)
            menu.close()
        if (forgetSheet.opened)
            forgetSheet.close()
        wifiPage.closePanel()
        root.section = next
    }

    function prevSection() {
        if (bluetoothPage.dialogOpen)
            return
        root.setSection(root.section - 1)
    }

    function nextSection() {
        if (bluetoothPage.dialogOpen)
            return
        root.setSection(root.section + 1)
    }

    function back() {
        if (bluetoothPage.back())
            return true
        if (forgetSheet.opened) {
            forgetSheet.close()
            return true
        }
        if (addressSheet.opened) {
            addressSheet.close()
            return true
        }
        if (menu.opened) {
            menu.close()
            return true
        }
        if (root.section === 0)
            return wifiPage.back()
        if (root.section === 4)
            return toolsPage.back()
        return false
    }

    function openMenu() {
        if (bluetoothPage.dialogOpen)
            return
        menu.model = root.menuModel()
        menu.open()
    }

    function menuModel() {
        const ask = { "label": qsTr("Kâtip'e sor"), "icon": "pen", "action": "assistant" }
        if (root.section === 0) {
            return [
                ask,
                { "label": qsTr("Yeniden tara"), "icon": "↻", "action": "scan" },
                { "label": qsTr("Gizli ağ ekle"), "icon": "lock", "action": "hidden",
                  "enabled": net.wirelessEnabled },
                { "label": net.wirelessEnabled ? qsTr("Wi-Fi kapat") : qsTr("Wi-Fi aç"),
                  "icon": "wifi", "action": "toggleWifi" }
            ]
        }
        if (root.section === 2) {
            return [
                ask,
                { "label": bluetooth.discovering ? qsTr("Taramayı durdur") : qsTr("Tara"),
                  "icon": "↻", "action": "btScan" },
                { "label": bluetooth.powered ? qsTr("Bluetooth kapat") : qsTr("Bluetooth aç"),
                  "icon": "bluetooth", "action": "btPower" },
                { "label": bluetooth.discoverable ? qsTr("Görünürlüğü kapat") : qsTr("Görünür yap · 2 dk"),
                  "icon": "eye", "action": "btVisible", "enabled": bluetooth.powered }
            ]
        }
        return [ ask, { "label": qsTr("Yenile"), "icon": "↻", "action": "scan" } ]
    }

    function runMenuAction(index) {
        var items = menu.model
        if (!items || index < 0 || index >= items.length)
            return
        var item = items[index]
        var action = item && item.action !== undefined ? String(item.action) : ""
        menu.close()
        if (action === "assistant")
            root.assistantRequested()
        else if (action === "scan")
            net.requestScan()
        else if (action === "hidden")
            wifiPage.openHidden()
        else if (action === "toggleWifi")
            net.setWirelessEnabled(!net.wirelessEnabled)
        else if (action === "btScan") {
            if (bluetooth.discovering)
                bluetooth.stopDiscovery()
            else
                bluetooth.startDiscovery()
        } else if (action === "btPower")
            bluetooth.setPowered(!bluetooth.powered)
        else if (action === "btVisible")
            bluetooth.setDiscoverable(!bluetooth.discoverable)
    }

    function addressModel() {
        var out = []
        var list = net.addresses()
        for (var i = 0; i < list.length; ++i) {
            var entry = list[i] || {}
            var family = entry.family !== undefined ? String(entry.family) : "IP"
            var address = entry.address !== undefined ? String(entry.address) : ""
            out.push({ "label": family + "  " + address, "icon": "" })
        }
        if (out.length === 0)
            out.push({ "label": qsTr("adres yok"), "icon": "", "enabled": false })
        return out
    }

    function showAddresses() {
        addressSheet.model = root.addressModel()
        addressSheet.open()
    }

    function askForget(ssid, connected) {
        forgetSheet.ssid = ssid
        forgetSheet.subtitle = connected ? qsTr("Bağlantı kesilir ve parolası silinir")
                                         : qsTr("Parolası silinir")
        forgetSheet.open()
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            if (root.back())
                event.accepted = true
            return
        }
    }

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "network"
        title: qsTr("Ağ")
        icon: "wifi"
        tabs: root.tabs
        currentTab: root.section
        onTabClicked: (index) => root.setSection(index)

        trailing: Row {
            spacing: 6
            visible: root.section === 0 || (root.section === 2 && bluetoothPage.usable)

            Text {
                height: 16
                verticalAlignment: Text.AlignVCenter
                text: root.section === 0 ? qsTr("Wi-Fi") : qsTr("Bluetooth")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }

            KToggle {
                id: wifiSwitch
                visible: root.section === 0
                kind: "network"
                onToggled: (value) => net.setWirelessEnabled(value)
            }
            KToggle {
                id: bluetoothSwitch
                visible: root.section === 2
                kind: "network"
                onToggled: (value) => bluetooth.setPowered(value)
            }
        }
    }

    Item {
        id: body
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }

        WifiPage {
            id: wifiPage
            anchors.fill: parent
            visible: root.section === 0
            active: root.active && root.section === 0
            net: net
            onMessage: (text, severity) => toast.show(text, severity)
            onDetailsRequested: root.showAddresses()
            onForgetRequested: (ssid, connected) => root.askForget(ssid, connected)
        }

        KabloPage {
            id: kabloPage
            anchors.fill: parent
            visible: root.section === 1
            active: root.active && root.section === 1
            net: net
        }

        BluetoothPage {
            id: bluetoothPage
            anchors.fill: parent
            visible: root.section === 2
            active: root.active && root.section === 2
            bluetooth: bluetooth
            onMessage: (text, severity) => toast.show(text, severity)
        }

        VpnPage {
            id: vpnPage
            anchors.fill: parent
            visible: root.section === 3
            active: root.active && root.section === 3
            tailscale: tailscale
        }

        ToolsPage {
            id: toolsPage
            anchors.fill: parent
            visible: root.section === 4
            active: root.active && root.section === 4
            net: net
            bluetooth: bluetooth
            tailscale: tailscale
            onTerminalRequested: (command) => root.terminalRequested(command)
            onMessage: (text, severity) => toast.show(text, severity)
        }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
        exits: root.section !== 0 || !wifiPage.panelOpen
    }

    KToast {
        id: toast
        z: 10
        anchors { horizontalCenter: parent.horizontalCenter; bottom: hintBar.top; bottomMargin: 8 }
    }

    KActionSheet {
        id: menu
        z: 20
        anchors.fill: parent
        kind: "network"
        title: qsTr("Ağ")
        onTriggered: (index) => root.runMenuAction(index)
        onClosed: root.restoreFocus()
    }

    KActionSheet {
        id: addressSheet
        z: 21
        anchors.fill: parent
        kind: "network"
        title: qsTr("Ayrıntılar")
        subtitle: qsTr("IPv4 / IPv6")
        onTriggered: (index) => addressSheet.close()
        onClosed: root.restoreFocus()
    }

    KActionSheet {
        id: forgetSheet
        property string ssid
        z: 21
        anchors.fill: parent
        kind: "network"
        title: qsTr("%1 unutulsun mu?").arg(forgetSheet.ssid)
        model: [{ "label": qsTr("Unut"), "icon": "" }, { "label": qsTr("Vazgeç"), "icon": "" }]
        onTriggered: (index) => {
            forgetSheet.close()
            if (index === 0)
                wifiPage.forget(forgetSheet.ssid)
        }
        onClosed: root.restoreFocus()
    }

    Connections {
        target: net
        ignoreUnknownSignals: true

        function onWirelessEnabledChanged() {
            wifiSwitch.checked = net.wirelessEnabled
        }
    }
}
