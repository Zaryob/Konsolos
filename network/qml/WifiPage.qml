import QtQuick
import Konsolos.Network
import Konsolos.Common

// Wi-Fi: nearby networks, inline password panel and connection details.
FocusScope {
    id: page

    property NetworkState net
    property bool active: false

    signal message(string text, string severity)
    signal detailsRequested()
    signal forgetRequested(string ssid, bool connected)
    signal hotspotRequested()
    signal panelRetryRequested(string ssid)

    property int currentIndex: 0
    property string selectedSsid: ""
    property string pendingSsid: ""
    property bool panelOpen: false
    property bool panelHidden: false
    property string panelSsid: ""
    property var panel: null        // the open WifiConnectPanel

    // The list is made anew at every scan, and with it the row that is being typed into. It
    // stands still while the password of a network is typed.
    readonly property var latestAps: page.net ? page.net.accessPoints : []
    property var aps: []
    onLatestApsChanged: page.updateList()

    function updateList() {
        if (!page.panelOpen || page.panelHidden)
            page.aps = page.latestAps
    }

    readonly property var info: page.net ? page.net.activeInfo : ({})
    readonly property color appColor: Theme.appColor("network")
    readonly property color appTint: Theme.appTint("network")

    function focusPage() {
        page.forceActiveFocus()
    }

    function apAt(index) {
        return (page.aps && index >= 0 && index < page.aps.length) ? page.aps[index] : null
    }

    // The connected network is selected: A opens its settings.
    readonly property bool onConnected: {
        const ap = page.apAt(page.currentIndex)
        return !!ap && ap.active === true
    }

    function ssidAt(index) {
        var ap = page.apAt(index)
        return (ap && ap.ssid !== undefined) ? String(ap.ssid) : ""
    }

    function indexOfSsid(ssid) {
        if (!ssid || ssid.length === 0 || !page.aps)
            return -1
        for (var i = 0; i < page.aps.length; ++i) {
            var ap = page.aps[i]
            if (ap && ap.ssid !== undefined && String(ap.ssid) === ssid)
                return i
        }
        return -1
    }

    function secured(ap) {
        var text = ap && ap.security !== undefined && ap.security !== null ? String(ap.security) : ""
        if (text.length === 0 || text === "—")
            return false
        var lower = text.toLocaleLowerCase()
        return lower !== "açık" && lower !== "acik" && lower !== "open"
    }

    // The list gets reordered; the selection is kept by SSID.
    function syncSelection() {
        var count = page.aps ? page.aps.length : 0
        if (count === 0) {
            page.currentIndex = 0
            page.selectedSsid = ""
            if (page.panelOpen && !page.panelHidden)
                page.closePanel()
            return
        }
        var index = page.indexOfSsid(page.selectedSsid)
        if (index < 0) {
            index = Math.max(0, Math.min(page.currentIndex, count - 1))
            page.selectedSsid = page.ssidAt(index)
        }
        page.currentIndex = index
        if (page.panelOpen && !page.panelHidden && page.indexOfSsid(page.panelSsid) < 0)
            page.closePanel()
    }

    function selectIndex(index) {
        page.currentIndex = index
        page.selectedSsid = page.ssidAt(index)
    }

    function move(delta) {
        var count = page.aps ? page.aps.length : 0
        if (count === 0)
            return
        page.selectIndex(((page.currentIndex + delta) % count + count) % count)
    }

    function openPanel(ssid, hidden) {
        page.panelSsid = ssid
        page.panelHidden = hidden
        page.panelOpen = true
    }

    function closePanel() {
        if (!page.panelOpen)
            return false
        page.panelOpen = false
        page.panelHidden = false
        page.panelSsid = ""
        page.updateList()
        page.forceActiveFocus()
        return true
    }

    function back() {
        return page.closePanel()
    }

    function connectNetwork(ssid, password, autoConnect) {
        if (!page.net || !ssid || ssid.length === 0)
            return
        page.pendingSsid = ssid
        page.net.connectTo(ssid, password, autoConnect)
    }

    function activateRow(index) {
        if (page.panelOpen)
            return
        var ap = page.apAt(index)
        if (!ap)
            return
        var ssid = ap.ssid !== undefined ? String(ap.ssid) : ""
        if (ssid.length === 0)
            return
        if (ap.active === true) {
            page.detailsRequested()
            return
        }
        if (ap.connecting === true)
            return
        if (ap.saved === true || !page.secured(ap)) {
            page.connectNetwork(ssid, "", true)
            return
        }
        page.openPanel(ssid, false)
    }

    function forgetCurrent() {
        const ap = page.apAt(page.currentIndex)
        if (ap && ap.saved === true && String(ap.ssid || "").length > 0)
            page.forgetRequested(String(ap.ssid), ap.active === true)
    }

    function forget(ssid) {
        if (page.net && ssid.length > 0)
            page.net.forget(ssid)
    }

    function openHidden() {
        page.closePanel()
        page.openPanel("", true)
    }

    function infoRows() {
        var data = page.info || {}
        return [
            { "label": qsTr("IP"), "value": data.ip && String(data.ip).length > 0 ? String(data.ip) : "—" },
            { "label": qsTr("Ağ geç."), "value": data.gateway && String(data.gateway).length > 0 ? String(data.gateway) : "—" },
            { "label": "DNS", "value": data.dns && String(data.dns).length > 0 ? String(data.dns) : "—" },
            { "label": qsTr("Sinyal"), "value": data.signal && String(data.signal).length > 0 ? String(data.signal) : "—" },
            { "label": qsTr("Hız"), "value": data.speed && String(data.speed).length > 0 ? String(data.speed) : "—" },
            { "label": "MAC", "value": data.mac && String(data.mac).length > 0 ? String(data.mac) : "—" }
        ]
    }

    onApsChanged: page.syncSelection()
    onActiveChanged: if (page.active) page.forceActiveFocus()
    onInfoChanged: {
        var current = page.info && page.info.ssid !== undefined ? String(page.info.ssid) : ""
        if (page.panelOpen && !page.panelHidden && current.length > 0 && current === page.panelSsid)
            page.closePanel()
    }

    Keys.onPressed: (event) => {
        if (page.panelOpen) {
            return
        }
        if (event.key === Qt.Key_Up) {
            page.move(-1)
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            page.move(1)
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            page.activateRow(page.currentIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_X) {
            page.forgetCurrent()
            event.accepted = true
        } else if (event.key === Qt.Key_Y) {
            if (page.net)
                page.net.requestScan()
            event.accepted = true
        }
    }

    Connections {
        target: page.net
        ignoreUnknownSignals: true

        function onActionFinished(ok, message) {
            var finishedSsid = page.pendingSsid
            page.pendingSsid = ""
            if (message !== undefined && message.length > 0)
                page.message(message, ok ? "ok" : "error")
            if (page.panelOpen && !page.panelHidden && finishedSsid.length > 0
                    && finishedSsid === page.panelSsid) {
                if (ok)
                    page.closePanel()
                else
                    page.panelRetryRequested(finishedSsid)
            }
        }
    }

    Row {
        anchors.fill: parent

        Item {
            id: listArea
            width: parent.width - 240
            height: parent.height

            Text {
                id: listTitle
                anchors { left: parent.left; top: parent.top; leftMargin: 12; topMargin: 8 }
                text: qsTr("YAKINDAKİ AĞLAR")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
            }

            Text {
                anchors { right: parent.right; top: parent.top; rightMargin: 12; topMargin: 8 }
                visible: page.net && page.net.scanning
                text: qsTr("taranıyor…")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10 }
            }

            KRowFlick {
                id: flick
                anchors { left: parent.left; right: parent.right; top: listTitle.bottom; bottom: parent.bottom
                          leftMargin: 8; rightMargin: 8; topMargin: 4 }
                column: listContent
                rows: apRows
                current: page.panelOpen && page.panelHidden ? -1 : page.currentIndex

                Column {
                    id: listContent
                    width: flick.width
                    spacing: 2

                    WifiConnectPanel {
                        id: hiddenPanel
                        width: parent.width
                        visible: page.panelOpen && page.panelHidden
                        askSsid: true
                        busy: page.net ? page.net.busy : false
                        onSubmitted: (ssid, password, autoConnect) => {
                            page.closePanel()
                            page.connectNetwork(ssid, password, autoConnect)
                        }
                        onCancelled: page.closePanel()
                        onVisibleChanged: {
                            if (!visible) return
                            page.panel = hiddenPanel
                            reset()
                        }
                    }

                    Repeater {
                        id: apRows
                        model: page.aps

                        delegate: Column {
                            id: rowColumn

                            required property int index
                            required property var modelData

                            readonly property bool selected: index === page.currentIndex
                            readonly property string rowSsid: modelData && modelData.ssid !== undefined
                                                             ? String(modelData.ssid) : ""
                            readonly property bool activeRow: modelData && modelData.active === true
                            readonly property bool saved: modelData && modelData.saved === true
                            readonly property bool securedRow: page.secured(modelData)
                            readonly property bool connecting: !activeRow
                                                                && ((modelData && modelData.connecting === true)
                                                                    || (page.pendingSsid.length > 0
                                                                        && page.pendingSsid === rowSsid
                                                                        && page.net && page.net.busy))

                            width: listContent.width
                            spacing: 2

                            Rectangle {
                                id: rowBox
                                width: parent.width
                                height: 40
                                radius: 8
                                color: rowColumn.selected ? page.appTint : "transparent"
                                border.width: 2
                                border.color: rowColumn.selected ? page.appColor : "transparent"

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        page.selectIndex(rowColumn.index)
                                        page.activateRow(rowColumn.index)
                                    }
                                }

                                SignalBars {
                                    id: bars
                                    anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                                    bars: rowColumn.modelData ? rowColumn.modelData.bars : 0
                                    color: page.appColor
                                }

                                Column {
                                    anchors { left: bars.right; leftMargin: 9; right: lockIcon.left; rightMargin: 6
                                              verticalCenter: parent.verticalCenter }
                                    spacing: 1

                                    Row {
                                        spacing: 6

                                        Text {
                                            text: rowColumn.modelData ? String(rowColumn.modelData.ssid) : ""
                                            color: Theme.text
                                            font { family: Theme.mono; pixelSize: 13; bold: true }
                                        }

                                        Rectangle {
                                            visible: rowColumn.activeRow
                                            width: chipText.implicitWidth + 12
                                            height: 15
                                            radius: 5
                                            color: Theme.chipBg

                                            Text {
                                                id: chipText
                                                anchors.centerIn: parent
                                                text: qsTr("bağlı")
                                                color: Theme.chipText
                                                font { family: Theme.mono; pixelSize: 10 }
                                            }
                                        }
                                    }

                                    Text {
                                        text: rowColumn.connecting
                                              ? qsTr("bağlanıyor…")
                                              : ((rowColumn.modelData ? String(rowColumn.modelData.band) : "") + " · "
                                                 + (rowColumn.saved ? qsTr("kayıtlı")
                                                                    : (rowColumn.securedRow
                                                                       ? String(rowColumn.modelData.security)
                                                                       : qsTr("açık"))))
                                        color: rowColumn.connecting ? page.appColor : Theme.muted
                                        font { family: Theme.mono; pixelSize: 10 }
                                    }
                                }

                                KIcon {
                                    id: lockIcon
                                    anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                                    visible: rowColumn.securedRow
                                    name: "lock"
                                    size: 12
                                    color: Theme.muted
                                }
                            }

                            WifiConnectPanel {
                                id: rowPanel
                                width: parent.width
                                visible: page.panelOpen && !page.panelHidden
                                         && page.panelSsid === rowColumn.rowSsid
                                askSsid: false
                                ssid: rowColumn.rowSsid
                                busy: page.net ? page.net.busy : false
                                onSubmitted: (submittedSsid, password, autoConnect) => {
                                    page.connectNetwork(page.panelSsid, password, autoConnect)
                                }
                                onCancelled: page.closePanel()
                                onVisibleChanged: {
                                    if (!visible) return
                                    page.panel = rowPanel
                                    reset()
                                }
                            }

                            Connections {
                                target: page

                                function onPanelRetryRequested(ssid) {
                                    if (rowPanel.visible && rowColumn.rowSsid === ssid)
                                        rowPanel.reset()
                                }
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            id: sideArea
            width: 240
            height: parent.height
            color: Theme.bar

            Rectangle {
                anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
                width: 1
                color: Theme.divider
            }

            Column {
                id: sideTop
                anchors { left: parent.left; right: parent.right; top: parent.top
                          leftMargin: 10; rightMargin: 10; topMargin: 10 }
                spacing: 8

                Text {
                    width: parent.width
                    text: page.info && page.info.connecting
                          ? qsTr("BAĞLANIYOR · %1").arg(page.info.connecting)
                          : page.info && page.info.hotspot
                          ? qsTr("ERİŞİM NOKTASI · %1").arg(page.info.hotspot)
                          : qsTr("ŞU AN · %1").arg(page.info && page.info.ssid && String(page.info.ssid).length > 0
                                                   ? String(page.info.ssid) : qsTr("bağlı değil"))
                    color: Theme.muted
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
                }

                Column {
                    width: parent.width
                    spacing: 5

                    Repeater {
                        model: page.infoRows()

                        delegate: Row {
                            required property var modelData

                            width: parent.width
                            spacing: 6

                            Text {
                                width: 58
                                text: modelData !== undefined ? String(modelData.label) : ""
                                color: Theme.muted
                                font { family: Theme.mono; pixelSize: 11 }
                            }
                            Text {
                                width: parent.width - 64
                                text: modelData !== undefined ? String(modelData.value) : "—"
                                color: Theme.text
                                elide: Text.ElideRight
                                font { family: Theme.mono; pixelSize: 11 }
                            }
                        }
                    }
                }
            }

            Rectangle {
                id: detailsButton
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom
                          leftMargin: 10; rightMargin: 10; bottomMargin: 10 }
                height: 34
                radius: 7
                color: "transparent"
                border.width: 1
                border.color: Theme.border

                Text {
                    anchors.centerIn: parent
                    text: qsTr("Bağlantı ayarları")
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: page.detailsRequested()
                }
            }

            Rectangle {
                id: hiddenButton
                anchors { left: parent.left; right: parent.right; bottom: detailsButton.top
                          leftMargin: 10; rightMargin: 10; bottomMargin: 8 }
                height: 34
                radius: 7
                color: "transparent"
                border.width: 1
                border.color: Theme.border

                Text {
                    anchors.centerIn: parent
                    text: qsTr("Gizli ağ ekle")
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: page.openHidden()
                }
            }

            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: hiddenButton.top
                          leftMargin: 10; rightMargin: 10; bottomMargin: 8 }
                height: 34
                radius: 7
                color: "transparent"
                border.width: 1
                border.color: page.info && page.info.hotspot ? page.appColor : Theme.border

                Text {
                    anchors.centerIn: parent
                    text: qsTr("Erişim noktası")
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: page.hotspotRequested()
                }
            }
        }
    }
}
