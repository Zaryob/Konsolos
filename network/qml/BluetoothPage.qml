import QtQuick
import Konsolos.Network
import Konsolos.Common

// Bluetooth: paired and nearby devices on the left, the selected one and the sound output on
// the right. Pairing and problems have their own views.
FocusScope {
    id: page

    property BluetoothState bluetooth
    property bool active: false

    signal message(string text, string severity)

    property int currentIndex: 0
    property string selectedPath: ""
    property string forgetPath: ""

    readonly property var devices: page.bluetooth ? page.bluetooth.devices : []
    readonly property string currentPath: page.pathAt(page.currentIndex)
    readonly property var current: page.deviceAt(page.currentIndex)
    readonly property int pairedCount: page.devices.filter((d) => d.paired).length
    readonly property color appColor: Theme.appColor("network")
    readonly property bool dialogOpen: !!page.bluetooth
                                       && (String(page.bluetooth.request.kind || "").length > 0
                                           || page.bluetooth.pairingStep.length > 0)
    readonly property string problem: page.bluetooth ? page.bluetooth.problem : ""
    readonly property bool usable: page.problem === "" && !!page.bluetooth && page.bluetooth.available
    readonly property bool on: page.usable && page.bluetooth.powered
    property int scanSeconds: 0
    // Looks for devices by itself, once, when nothing has been paired yet.
    property bool autoScanned: false

    readonly property var hints: {
        const menu = { "key": "START", "label": qsTr("Menü"), "trailing": true }
        const swap = { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
        const section = { "key": "L/R", "label": qsTr("Bölüm") }
        if (page.dialogOpen)
            return pairDialog.hints
        if (page.problem !== "")
            return page.problem === "blocked-hard" || page.problem === "adapter" ? [{ "key": "Y", "label": qsTr("Yeniden dene") }, section, menu, swap]
                 : [{ "key": "A", "label": problemView.fixLabel }, { "key": "Y", "label": qsTr("Yeniden dene") }, section, menu, swap]
        if (!page.on)
            return [{ "key": "A", "label": qsTr("Bluetooth aç") }, section, menu, swap]
        if (detail.stop >= 0)
            return [{ "key": "▲▼", "label": qsTr("Seç") }, { "key": "A", "label": qsTr("Uygula") },
                    { "key": "◀", "label": qsTr("Liste") }, menu, swap]
        const list = []
        if (page.current)
            list.push({ "key": "A", "label": page.current.connected ? qsTr("Ayır") : page.current.paired ? qsTr("Bağlan") : qsTr("Eşle") })
        if (page.current && page.current.paired)
            list.push({ "key": "X", "label": qsTr("Unut") })
        list.push({ "key": "Y", "label": page.bluetooth.discovering ? qsTr("Durdur") : qsTr("Tara") })
        return list.concat([{ "key": "▶", "label": qsTr("Ses") }, menu, swap])
    }

    function focusPage() {
        if (page.dialogOpen) {
            pairDialog.forceActiveFocus()
            return
        }
        page.forceActiveFocus()
    }

    function deviceAt(index) {
        return (page.devices && index >= 0 && index < page.devices.length) ? page.devices[index] : null
    }

    function pathAt(index) {
        var d = page.deviceAt(index)
        return (d && d.path !== undefined) ? String(d.path) : ""
    }

    function indexOfPath(path) {
        if (!path || path.length === 0 || !page.devices)
            return -1
        for (var i = 0; i < page.devices.length; ++i) {
            var d = page.devices[i]
            if (d && d.path !== undefined && String(d.path) === path)
                return i
        }
        return -1
    }

    // The list is reordered while scanning; the selection is kept by path.
    function syncSelection() {
        var count = page.devices ? page.devices.length : 0
        if (count === 0) {
            page.currentIndex = 0
            page.selectedPath = ""
            page.forgetPath = ""
            detail.stop = -1
            return
        }
        var index = page.indexOfPath(page.selectedPath)
        if (index < 0) {
            index = Math.max(0, Math.min(page.currentIndex, count - 1))
            page.selectedPath = page.pathAt(index)
        }
        page.currentIndex = index
        if (page.forgetPath.length > 0 && page.indexOfPath(page.forgetPath) < 0)
            page.forgetPath = ""
    }

    function selectIndex(index) {
        page.currentIndex = index
        page.selectedPath = page.pathAt(index)
        page.forgetPath = ""
    }

    function move(delta) {
        var count = page.devices ? page.devices.length : 0
        if (count === 0)
            return
        page.selectIndex(((page.currentIndex + delta) % count + count) % count)
    }

    function activateRow(path) {
        if (!path || path.length === 0 || !page.bluetooth)
            return
        var index = page.indexOfPath(path)
        if (index < 0)
            return
        var d = page.devices[index]
        if (d.connected === true)
            page.bluetooth.disconnectDevice(String(d.path))
        else if (d.paired === true)
            page.bluetooth.connectDevice(String(d.path))
        else
            page.bluetooth.pair(String(d.path))
    }

    function forgetRow(path) {
        if (!path || path.length === 0)
            return
        var index = page.indexOfPath(path)
        if (index < 0)
            return
        var d = page.devices[index]
        if (d.paired !== true)
            return
        if (page.forgetPath !== path) {
            page.forgetPath = path
            page.message(qsTr("%1 unutulsun mu? X ile onayla").arg(String(d.name)), "info")
            return
        }
        page.forgetPath = ""
        if (page.bluetooth)
            page.bluetooth.forget(String(d.path))
    }

    function toggleDiscovery() {
        if (!page.bluetooth || !page.bluetooth.available)
            return
        if (!page.bluetooth.powered) {
            page.bluetooth.setPowered(true)
            return
        }
        if (page.bluetooth.discovering)
            page.bluetooth.stopDiscovery()
        else
            page.bluetooth.startDiscovery()
    }

    function back() {
        if (page.dialogOpen) {
            page.cancelPairing()
            return true
        }
        if (detail.stop >= 0) {
            detail.stop = -1
            return true
        }
        return false
    }

    function cancelPairing() {
        if (page.bluetooth.pairingPath !== "")
            page.bluetooth.cancelPairing(page.bluetooth.pairingPath)
        else
            page.bluetooth.answer(false, "")
    }

    function autoScan() {
        if (!page.active || !page.on || page.autoScanned || page.pairedCount > 0)
            return
        page.autoScanned = true
        page.bluetooth.startDiscovery()
    }

    function fixProblem() {
        if (page.problem === "blocked")
            page.bluetooth.unblock()
        else if (page.problem === "service")
            page.bluetooth.startService()
        else
            page.bluetooth.refresh()
    }

    function runAction(name) {
        if (name === "toggle" || name === "pair")
            page.activateRow(page.currentPath)
        else if (name === "forget")
            page.forgetRow(page.currentPath)
        else if (name === "discoverable")
            page.bluetooth.setDiscoverable(!page.bluetooth.discoverable)
    }

    AudioOutputs {
        id: sound
        active: page.active && page.on
        onSelectFailed: page.message(qsTr("Ses çıkışı değiştirilemedi"), "error")
    }

    Timer {
        interval: 1000; repeat: true
        running: page.active && !!page.bluetooth && page.bluetooth.discovering
        onRunningChanged: page.scanSeconds = 0
        onTriggered: page.scanSeconds = Math.min(30, page.scanSeconds + 1)
    }
    // Nothing on the bus tells when the switch or the adapter comes back.
    Timer {
        interval: 2000; repeat: true
        running: page.active && page.problem !== ""
        onTriggered: page.bluetooth.refresh()
    }

    onDevicesChanged: page.syncSelection()
    onOnChanged: page.autoScan()
    onActiveChanged: {
        detail.stop = -1
        page.autoScanned = false
        if (page.active) {
            page.focusPage()
            page.autoScan()
        }
    }
    onDialogOpenChanged: {
        if (page.dialogOpen) {
            pairDialog.forceActiveFocus()
        } else if (page.active) {
            // The box gives up its focus when it hides, and the page gets its keys back.
            pairDialog.focus = false
            page.forceActiveFocus()
        }
    }

    Keys.onPressed: (event) => {
        if (page.dialogOpen)
            return
        const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter
        if (page.problem !== "") {
            if (event.key === Qt.Key_Y)
                page.bluetooth.refresh()
            else if (enter && page.problem !== "blocked-hard")
                page.fixProblem()
            else
                return
            event.accepted = true
        } else if (!page.on) {
            if (!enter && event.key !== Qt.Key_Y)
                return
            page.toggleDiscovery()
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            if (detail.stop < 0 && detail.stopCount > 0)
                detail.stop = 0
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            detail.stop = -1
            event.accepted = true
        } else if (detail.stop >= 0 && (event.key === Qt.Key_Up || event.key === Qt.Key_Down)) {
            const next = detail.stop + (event.key === Qt.Key_Up ? -1 : 1)
            detail.stop = (next + detail.stopCount) % detail.stopCount
            event.accepted = true
        } else if (detail.stop >= 0 && enter) {
            detail.activate()
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            page.move(-1)
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            page.move(1)
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            page.activateRow(page.currentPath)
            event.accepted = true
        } else if (event.key === Qt.Key_X) {
            page.forgetRow(page.currentPath)
            event.accepted = true
        } else if (event.key === Qt.Key_Y) {
            page.toggleDiscovery()
            event.accepted = true
        }
    }

    Connections {
        target: page.bluetooth
        ignoreUnknownSignals: true
        function onMessage(text, error) { page.message(text, error ? "error" : "ok") }
    }

    BluetoothProblem {
        id: problemView
        anchors.fill: parent
        visible: page.problem !== ""
        problem: page.problem
        onFixRequested: page.fixProblem()
    }

    Column {
        anchors.centerIn: parent
        width: parent.width - 40
        spacing: 8
        visible: page.usable && !page.on

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Bluetooth kapalı")
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 14; bold: true }
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Açmak için A'ya basın")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    Item {
        id: listPane
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        width: 432
        visible: page.on

        Item {
            id: headerRow
            anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 18; rightMargin: 18; topMargin: 8 }
            height: 16

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: page.pairedCount > 0 ? qsTr("EŞLEŞMİŞ CİHAZLAR · %1").arg(page.pairedCount) : qsTr("CİHAZLAR")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
            }
            Text {
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                visible: page.pairedCount > 0 && page.bluetooth.discovering
                text: qsTr("taranıyor · %1 sn").arg(30 - page.scanSeconds)
                color: page.appColor
                font { family: Theme.mono; pixelSize: 10 }
            }
        }

        BluetoothRadar {
            id: radar
            anchors { top: headerRow.bottom; topMargin: page.devices.length > 0 ? 14 : 90; horizontalCenter: parent.horizontalCenter }
            visible: page.pairedCount === 0 && page.devices.length < 5
            scanning: page.on && page.bluetooth.discovering
            seconds: page.scanSeconds
            found: page.devices.length
        }

        KRowFlick {
            id: listFlick
            anchors { left: parent.left; right: parent.right; bottom: footer.top
                      top: radar.visible ? radar.bottom : headerRow.bottom
                      leftMargin: 8; rightMargin: 8; topMargin: 6 }
            column: listContent
            rows: deviceRows
            current: page.currentIndex

            Column {
                id: listContent
                width: listFlick.width

                Repeater {
                    id: deviceRows
                    model: page.devices

                    Item {
                        id: rowBox
                        required property int index
                        required property var modelData
                        // The first device that is not paired starts the second group.
                        readonly property bool heads: !modelData.paired && (index === 0 || page.devices[index - 1].paired === true)
                        width: listContent.width
                        height: row.height + (heads ? 24 : 2)

                        Text {
                            x: 10; y: 6
                            visible: rowBox.heads
                            text: qsTr("YAKINDAKİ · %1").arg(page.devices.length - page.pairedCount)
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
                        }
                        BluetoothRow {
                            id: row
                            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                            device: rowBox.modelData
                            selected: rowBox.index === page.currentIndex && detail.stop < 0
                            busy: page.bluetooth.busyPath !== "" && page.bluetooth.busyPath === rowBox.modelData.path
                            soundHere: sound.current.bluetooth === true && sound.current.address === rowBox.modelData.address
                            onClicked: { detail.stop = -1; page.selectIndex(rowBox.index); page.forceActiveFocus() }
                        }
                    }
                }
            }
        }

        Text {
            id: footer
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 18; bottomMargin: 6 }
            text: page.usable && page.bluetooth.discoverable
                  ? qsTr("2 dakika görünür · adı: %1").arg(page.bluetooth.adapterAlias)
                  : qsTr("başka cihazlara görünmüyor · adı: %1").arg(page.bluetooth ? page.bluetooth.adapterAlias : "")
            color: Theme.muted
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 10 }
        }
    }

    BluetoothDetail {
        id: detail
        anchors { left: listPane.right; right: parent.right; top: parent.top; bottom: parent.bottom }
        visible: page.on
        device: page.current
        sound: sound
        discoverable: page.on && page.bluetooth.discoverable
        onAction: (name) => page.runAction(name)
        onOutputChosen: (id) => sound.select(id)
    }

    BluetoothPairDialog {
        id: pairDialog
        anchors.fill: parent
        visible: page.dialogOpen
        request: page.bluetooth ? page.bluetooth.request : ({})
        step: page.bluetooth ? page.bluetooth.pairingStep : ""
        device: page.bluetooth ? page.deviceAt(page.indexOfPath(page.bluetooth.pairingPath)) : null
        onAccepted: (text) => page.bluetooth.answer(true, text)
        onRejected: page.bluetooth.answer(false, "")
        onCanceled: page.cancelPairing()
    }
}
