import QtQuick
import Konsolos.Network
import Konsolos.Common

// Tools: interface cards and Ping / DNS / Trace route / Speed test / Ports.
FocusScope {
    id: page

    property NetworkState net
    property BluetoothState bluetooth
    property TailscaleStatus tailscale
    property bool active: false

    signal terminalRequested(string command)
    signal message(string text, string severity)

    property int toolIndex: 0
    property string target: "1.1.1.1"
    property var targetCache: ({ "0": "1.1.1.1", "1": "debian.org", "2": "1.1.1.1", "3": "", "4": "" })
    property string traceError: ""
    property string speedError: ""
    property string portsError: ""

    readonly property var toolNames: [qsTr("Ping"), qsTr("DNS"), qsTr("Yol izle"), qsTr("Hız testi"), qsTr("Portlar")]
    readonly property color appColor: Theme.appColor("network")
    readonly property color appTint: Theme.appTint("network")

    readonly property bool running: page.toolIndex === 0 ? ping.running
                                   : page.toolIndex === 1 ? dns.running
                                   : page.toolIndex === 2 ? trace.running
                                   : page.toolIndex === 3 ? speed.running
                                   : ports.running
    readonly property bool available: page.toolIndex === 2 ? trace.available
                                    : page.toolIndex === 3 ? speed.available
                                    : page.toolIndex === 4 ? ports.available
                                    : true
    readonly property bool needsTarget: page.toolIndex !== 4
    readonly property bool canRun: page.available && (!page.needsTarget || page.target.length > 0)

    // Arrow keys only select the target; A starts typing. Otherwise L and R would be
    // typed into the field instead of changing the section.
    property bool targetSelected: false
    readonly property bool editing: targetField.input.activeFocus

    function focusPage() {
        page.targetSelected = false
        page.stopEditing()
    }

    // Moves a result longer than its card; false when there is nothing (more) to move.
    function scrollResult(direction) {
        const end = Math.max(0, resultFlick.contentHeight - resultFlick.height)
        const to = Math.max(0, Math.min(end, resultFlick.contentY + direction * 48))
        if (!resultCard.visible || to === resultFlick.contentY)
            return false
        resultFlick.contentY = to
        return true
    }

    // The page is a focus scope: without dropping the field first, focus goes back to it.
    function stopEditing() {
        targetField.input.focus = false
        page.forceActiveFocus()
    }

    function setTool(index) {
        if (index < 0 || index >= page.toolNames.length || index === page.toolIndex)
            return
        page.targetCache[String(page.toolIndex)] = page.target
        if (ping.running)
            ping.stop()
        if (dns.running)
            dns.stop()
        if (trace.running)
            trace.stop()
        if (speed.running)
            speed.stop()
        if (ports.running)
            ports.stop()
        page.toolIndex = index
        page.target = page.targetCache[String(index)] !== undefined ? String(page.targetCache[String(index)]) : ""
        targetField.text = page.target
        page.focusPage()
    }

    function toggleRun() {
        if (!page.canRun && !page.running)
            return
        if (page.toolIndex === 0) {
            if (ping.running)
                ping.stop()
            else
                ping.start(page.target)
            return
        }
        if (page.toolIndex === 1) {
            if (dns.running)
                dns.stop()
            else
                dns.start(page.target)
            return
        }
        if (page.toolIndex === 2) {
            if (!trace.available)
                return
            if (trace.running)
                trace.stop()
            else
                trace.start(page.target)
            return
        }
        if (page.toolIndex === 3) {
            if (!speed.available)
                return
            if (speed.running)
                speed.stop()
            else
                speed.start(page.target)
            return
        }
        if (!ports.available)
            return
        if (ports.running)
            ports.stop()
        else
            ports.start()
    }

    function currentCommand() {
        if (page.toolIndex === 0)
            return ping.commandLine()
        if (page.toolIndex === 1)
            return dns.commandLine()
        if (page.toolIndex === 2)
            return trace.commandLine()
        if (page.toolIndex === 3)
            return speed.commandLine()
        return ports.commandLine()
    }

    function copyCommand() {
        var command = page.currentCommand()
        if (!command || command.length === 0) {
            page.message(qsTr("komut hazır değil"), "info")
            return
        }
        page.terminalRequested(command)
    }

    function back() {
        if (page.editing) {
            page.stopEditing()
            return true
        }
        return false
    }

    function msText(value) {
        if (!isFinite(value) || value <= 0)
            return "—"
        return Math.round(value) + " ms"
    }

    function listText(lines, emptyText) {
        if (!lines || lines.length === 0)
            return emptyText
        return lines.join("\n")
    }

    function speedText() {
        if (page.speedError.length > 0)
            return page.speedError
        if (!speed.hasResult)
            return qsTr("sonuç yok")
        var text = speed.resultText
        if (!text || text.length === 0)
            text = qsTr("%1 Mb/sn").arg((speed.bitsPerSecond / 1000000).toFixed(1))
        return text
    }

    function portsText() {
        if (page.portsError.length > 0)
            return page.portsError
        var rows = ports.rows
        if (!rows || rows.length === 0)
            return qsTr("kayıt yok")
        var lines = []
        for (var i = 0; i < rows.length; ++i) {
            var row = rows[i] || {}
            lines.push((row.proto || "") + "  " + (row.local || "") + "  " + (row.process || ""))
        }
        return lines.join("\n")
    }

    function resultText() {
        if (page.toolIndex === 1)
            return page.listText(dns.results, qsTr("sonuç yok"))
        if (page.toolIndex === 2)
            return page.traceError.length > 0 ? page.traceError : page.listText(trace.lines, qsTr("çıktı yok"))
        if (page.toolIndex === 3)
            return page.speedText()
        if (page.toolIndex === 4)
            return page.portsText()
        return ""
    }

    function targetPlaceholder() {
        if (page.toolIndex === 1)
            return "debian.org"
        if (page.toolIndex === 3)
            return qsTr("iperf3 sunucusu")
        return "1.1.1.1"
    }

    function isWifiType(type) {
        var lower = type ? String(type).toLocaleLowerCase() : ""
        return lower.indexOf("wifi") === 0 || lower.indexOf("wireless") === 0
    }

    function isEthernetType(type) {
        var lower = type ? String(type).toLocaleLowerCase() : ""
        return lower.length === 0 || lower.indexOf("ethernet") === 0 || lower.indexOf("802-3") === 0
    }

    function interfaceIcon(type) {
        var lower = type ? String(type).toLocaleLowerCase() : ""
        if (page.isWifiType(lower))
            return "wifi"
        if (lower.indexOf("bt") === 0 || lower.indexOf("bluetooth") === 0)
            return "bluetooth"
        if (lower.indexOf("usb") === 0 || lower.indexOf("gsm") === 0 || lower.indexOf("modem") === 0)
            return "usb"
        return "ethernet"
    }

    function wifiSubtitle(device) {
        var info = page.net ? page.net.activeInfo : ({})
        if (info && info.connecting)
            return String(info.connecting)
        if (!device || device.active !== true)
            return qsTr("bağlı değil")
        var ssid = info && info.ssid !== undefined ? String(info.ssid) : ""
        var ip = device.ip4 !== undefined ? String(device.ip4) : ""
        if (ssid.length > 0 && ip.length > 0)
            return ssid + " · " + ip
        if (ssid.length > 0)
            return ssid
        return ip.length > 0 ? ip : qsTr("bağlı değil")
    }

    function ethernetSubtitle(device) {
        if (!device || device.active !== true)
            return qsTr("kablo takılı değil")
        var ip = device.ip4 !== undefined ? String(device.ip4) : ""
        return ip.length > 0 ? ip : qsTr("kablo bağlı")
    }

    function deviceDetail(device, type) {
        if (!device)
            return ""
        if (page.isWifiType(type))
            return page.wifiSubtitle(device)
        if (page.isEthernetType(type)) {
            if (device.active !== true)
                return page.ethernetSubtitle(device)
            var address = device.ip4 !== undefined ? String(device.ip4) : ""
            return address.length > 0 ? address : qsTr("kablo bağlı")
        }
        if (device.active === true && device.ip4 !== undefined && String(device.ip4).length > 0) {
            var connection = device.connection !== undefined ? String(device.connection) : ""
            return connection.length > 0 ? connection + " · " + String(device.ip4) : String(device.ip4)
        }
        return device.state !== undefined && String(device.state).length > 0
                ? String(device.state) : qsTr("bağlı değil")
    }

    function deviceState(device, type) {
        if (!device)
            return ""
        if (device.active === true)
            return device.ip4 !== undefined && String(device.ip4).length > 0 ? qsTr("bağlı") : qsTr("bağlanıyor")
        if (page.isEthernetType(type))
            return qsTr("yok")
        return device.state !== undefined && String(device.state).length > 0
                ? String(device.state) : qsTr("kapalı")
    }

    function interfaceCards() {
        var out = []
        var devices = page.net ? page.net.devices : []
        for (var i = 0; i < devices.length; ++i) {
            var device = devices[i]
            if (!device || device.iface === undefined)
                continue
            var iface = String(device.iface)
            if (iface.indexOf("lo") === 0)
                continue
            var type = device.type !== undefined ? String(device.type) : ""
            out.push({
                "name": iface,
                "detail": page.deviceDetail(device, type),
                "state": page.deviceState(device, type),
                "tone": device.active === true ? Theme.ok : Theme.muted,
                "icon": page.interfaceIcon(type)
            })
        }
        if (page.bluetooth && page.bluetooth.available) {
            out.push({
                "name": "Bluetooth",
                "detail": page.bluetooth.powered ? qsTr("adaptör açık") : qsTr("adaptör kapalı"),
                "state": page.bluetooth.powered ? qsTr("açık") : qsTr("kapalı"),
                "tone": page.bluetooth.powered ? Theme.blue : Theme.muted,
                "icon": "bluetooth"
            })
        }
        if (page.tailscale && page.tailscale.available) {
            var detail = page.tailscale.selfIp
            if (page.tailscale.peerCount > 0)
                detail = qsTr("%1 · %2 cihaz").arg(page.tailscale.selfIp).arg(page.tailscale.peerCount)
            out.push({
                "name": "tailscale0",
                "detail": detail,
                "state": page.tailscale.stateText,
                "tone": Theme.ok,
                "icon": "shield"
            })
        }
        return out
    }

    PingTool { id: ping }
    DnsTool { id: dns }
    TraceTool { id: trace }
    SpeedTool { id: speed }
    PortsTool { id: ports }

    onActiveChanged: {
        if (page.active) {
            page.focusPage()
            return
        }
        if (ping.running)
            ping.stop()
        if (dns.running)
            dns.stop()
        if (trace.running)
            trace.stop()
        if (speed.running)
            speed.stop()
        if (ports.running)
            ports.stop()
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Left) {
            page.setTool((page.toolIndex + page.toolNames.length - 1) % page.toolNames.length)
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            page.setTool((page.toolIndex + 1) % page.toolNames.length)
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            if (page.needsTarget && !page.targetSelected && !page.editing)
                page.targetSelected = true
            else
                page.scrollResult(1)
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            if (page.editing)
                page.stopEditing()
            else if (!page.scrollResult(-1))
                page.targetSelected = false
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (page.targetSelected)
                targetField.input.forceActiveFocus()
            else
                page.toggleRun()
            event.accepted = true
        } else if (event.key === Qt.Key_Escape && page.editing) {
            page.stopEditing()
            event.accepted = true
        } else if (event.key === Qt.Key_Y) {
            page.copyCommand()
            event.accepted = true
        }
    }

    Connections {
        target: trace
        ignoreUnknownSignals: true

        function onUnavailable(message) {
            page.traceError = message
            page.message(message, "error")
        }

        function onLinesChanged() {
            if (trace.lines.length > 0)
                page.traceError = ""
        }
    }

    Connections {
        target: speed
        ignoreUnknownSignals: true

        function onUnavailable(message) {
            page.speedError = message
            page.message(message, "error")
        }

        function onFinished(ok, message) {
            if (ok)
                page.speedError = ""
            else if (message !== undefined && message.length > 0)
                page.speedError = message
        }
    }

    Connections {
        target: ports
        ignoreUnknownSignals: true

        function onFinished(ok, message) {
            if (!ok && message !== undefined && message.length > 0) {
                page.portsError = message
                page.message(message, "error")
            } else if (ok) {
                page.portsError = ""
            }
        }
    }

    Row {
        anchors.fill: parent

        Item {
            id: interfaces
            width: 212
            height: parent.height

            Rectangle {
                anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
                width: 1
                color: Theme.divider
            }

            Text {
                id: interfaceTitle
                anchors { left: parent.left; top: parent.top; leftMargin: 10; topMargin: 8 }
                text: qsTr("ARAYÜZLER")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.6 }
            }

            Flickable {
                id: interfaceFlick
                anchors { left: parent.left; right: parent.right; top: interfaceTitle.bottom; bottom: parent.bottom
                          leftMargin: 8; rightMargin: 8; topMargin: 6 }
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                contentWidth: width
                contentHeight: interfaceColumn.implicitHeight

                Column {
                    id: interfaceColumn
                    width: interfaceFlick.width
                    spacing: 5

                    Repeater {
                        model: page.interfaceCards()

                        delegate: Rectangle {
                            id: card

                            required property var modelData

                            readonly property string cardName: modelData && modelData.name !== undefined ? String(modelData.name) : ""
                            readonly property string cardDetail: modelData && modelData.detail !== undefined ? String(modelData.detail) : ""
                            readonly property string cardState: modelData && modelData.state !== undefined ? String(modelData.state) : ""
                            readonly property color cardTone: modelData && modelData.tone !== undefined ? modelData.tone : Theme.muted
                            readonly property string cardIcon: modelData && modelData.icon !== undefined ? String(modelData.icon) : "ethernet"

                            width: interfaceColumn.width
                            height: 46
                            radius: 9
                            color: Theme.panel
                            border.width: 2
                            border.color: Theme.divider

                            Row {
                                anchors { fill: parent; leftMargin: 9; rightMargin: 9 }
                                spacing: 8

                                Item {
                                    id: iconBox
                                    width: 16
                                    height: parent.height

                                    KIcon {
                                        anchors.centerIn: parent
                                        name: card.cardIcon
                                        color: card.cardTone
                                        size: 16
                                    }
                                }

                                Item {
                                    id: textBox
                                    width: parent.width - iconBox.width - stateBox.width - 16
                                    height: parent.height

                                    Column {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width
                                        spacing: 1

                                        Text {
                                            width: parent.width
                                            text: card.cardName
                                            color: Theme.text
                                            elide: Text.ElideRight
                                            font { family: Theme.mono; pixelSize: 12; bold: true }
                                        }

                                        Text {
                                            width: parent.width
                                            text: card.cardDetail
                                            color: Theme.muted
                                            elide: Text.ElideRight
                                            font { family: Theme.mono; pixelSize: 10 }
                                        }
                                    }
                                }

                                Item {
                                    id: stateBox
                                    width: 56
                                    height: parent.height

                                    Text {
                                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                                        width: parent.width
                                        horizontalAlignment: Text.AlignRight
                                        text: card.cardState
                                        color: card.cardTone
                                        elide: Text.ElideRight
                                        font { family: Theme.mono; pixelSize: 10 }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Item {
            id: tools
            width: parent.width - interfaces.width
            height: parent.height

            Row {
                id: tabRow
                anchors { left: parent.left; right: parent.right; top: parent.top
                          leftMargin: 10; rightMargin: 10; topMargin: 8 }
                spacing: 6

                Repeater {
                    model: page.toolNames

                    delegate: Rectangle {
                        required property int index
                        required property var modelData

                        readonly property bool selected: index === page.toolIndex

                        height: 32
                        width: tabLabel.implicitWidth + 20
                        radius: 7
                        color: selected ? page.appTint : "transparent"
                        border.width: selected ? 2 : 1
                        border.color: selected ? page.appColor : Theme.border

                        Text {
                            id: tabLabel
                            anchors.centerIn: parent
                            text: modelData !== undefined ? String(modelData) : ""
                            color: selected ? Theme.text : Theme.textSoft
                            font { family: Theme.mono; pixelSize: 12; bold: selected }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: page.setTool(index)
                        }
                    }
                }
            }

            Item {
                id: targetRow
                anchors { left: parent.left; right: parent.right; top: tabRow.bottom
                          leftMargin: 10; rightMargin: 10; topMargin: 8 }
                height: targetField.visible ? Math.max(targetField.implicitHeight, Theme.fieldHeight) : Theme.fieldHeight

                KField {
                    id: targetField
                    anchors { left: parent.left; right: runButton.left; top: parent.top; rightMargin: 8 }
                    visible: page.toolIndex !== 4
                    kind: "network"
                    label: qsTr("Hedef")
                    text: page.target
                    placeholder: page.targetPlaceholder()
                    onEdited: (value) => page.target = value
                    selected: page.targetSelected
                    onAccepted: {
                        page.focusPage()
                        page.toggleRun()
                    }
                }

                Rectangle {
                    id: runButton
                    anchors { right: parent.right; bottom: parent.bottom }
                    width: 96
                    height: Theme.fieldHeight
                    radius: 7
                    color: page.canRun || page.running ? page.appColor : Theme.keycap

                    Text {
                        anchors.centerIn: parent
                        text: page.running ? qsTr("Durdur") : qsTr("Çalıştır")
                        color: page.canRun || page.running ? Theme.ink : Theme.muted
                        font { family: Theme.mono; pixelSize: 12; bold: true }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: page.toggleRun()
                    }
                }
            }

            Item {
                id: content
                anchors { left: parent.left; right: parent.right; top: targetRow.bottom; bottom: parent.bottom
                          leftMargin: 10; rightMargin: 10; topMargin: 8; bottomMargin: 10 }

                Item {
                    id: pingPane
                    anchors.fill: parent
                    visible: page.toolIndex === 0

                    Rectangle {
                        id: chartCard
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        height: 92
                        radius: 9
                        color: Theme.panel
                        border.width: 1
                        border.color: Theme.border

                        Text {
                            id: chartTitle
                            anchors { left: parent.left; top: parent.top; leftMargin: 8; topMargin: 8 }
                            text: qsTr("gecikme · ms")
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }

                        Text {
                            anchors { right: parent.right; top: parent.top; rightMargin: 8; topMargin: 8 }
                            text: qsTr("%1 paket").arg(ping.sent)
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }

                        PingSparkline {
                            anchors { left: parent.left; right: parent.right; top: chartTitle.bottom; bottom: parent.bottom
                                      margins: 8 }
                            values: ping.samples
                            average: ping.avgMs
                        }
                    }

                    Row {
                        id: tiles
                        anchors { left: parent.left; right: parent.right; top: chartCard.bottom; topMargin: 8 }
                        spacing: 6

                        StatTile {
                            width: (tiles.width - 18) / 4
                            label: qsTr("EN AZ")
                            value: page.msText(ping.minMs)
                        }
                        StatTile {
                            width: (tiles.width - 18) / 4
                            label: qsTr("ORT.")
                            value: page.msText(ping.avgMs)
                        }
                        StatTile {
                            width: (tiles.width - 18) / 4
                            label: qsTr("EN ÇOK")
                            value: page.msText(ping.maxMs)
                            valueColor: ping.maxMs > 30 ? Theme.accent : Theme.text
                        }
                        StatTile {
                            width: (tiles.width - 18) / 4
                            label: qsTr("KAYIP")
                            value: qsTr("%%1").arg(Math.round(ping.lossPercent))
                            valueColor: ping.lossPercent > 0 ? Theme.danger : Theme.ok
                        }
                    }
                }

                Rectangle {
                    id: resultCard
                    anchors.fill: parent
                    visible: page.toolIndex >= 1
                    radius: 9
                    color: Theme.panel
                    border.width: 1
                    border.color: Theme.border

                    Flickable {
                        id: resultFlick
                        anchors { fill: parent; margins: 10 }
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        contentWidth: width
                        contentHeight: resultText.implicitHeight

                        Text {
                            id: resultText
                            width: resultFlick.width
                            text: page.resultText()
                            color: Theme.textSoft
                            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                    }
                }
            }
        }
    }
}
