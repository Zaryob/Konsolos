import QtQuick
import Konsolos.Network
import Konsolos.Common

// Bluetooth: adapter, list of devices, pairing and connecting.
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
    readonly property color appColor: Theme.appColor("network")
    readonly property color appTint: Theme.appTint("network")
    readonly property bool dialogOpen: page.bluetooth && page.bluetooth.request
                                        && String(page.bluetooth.request.kind || "").length > 0
    readonly property bool adapterMissing: !page.bluetooth || !page.bluetooth.available
    readonly property bool adapterOff: page.bluetooth && page.bluetooth.available
                                        && !page.bluetooth.powered
    readonly property bool listEmpty: page.bluetooth && page.bluetooth.available
                                       && page.bluetooth.powered && page.devices.length === 0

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
        listFlick.contentY = Math.max(0, Math.min(listFlick.contentHeight - listFlick.height,
                                                   page.currentIndex * 42 - 60))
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
            if (page.bluetooth)
                page.bluetooth.answer(false, "")
            return true
        }
        return false
    }

    onDevicesChanged: page.syncSelection()
    onActiveChanged: if (page.active) page.focusPage()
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
        if (event.key === Qt.Key_Up) {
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

        function onMessage(text, error) {
            if (error)
                powerSwitch.checked = page.bluetooth ? page.bluetooth.powered : false
            page.message(text, error ? "error" : "ok")
        }

        function onChanged() {
            powerSwitch.checked = page.bluetooth ? page.bluetooth.powered : false
        }
    }

    Item {
        id: headerRow
        anchors { left: parent.left; right: parent.right; top: parent.top
                  leftMargin: 12; rightMargin: 12; topMargin: 8 }
        height: 22

        Text {
            id: titleLabel
            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
            text: qsTr("CİHAZLAR")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }

        Text {
            anchors { left: titleLabel.right; leftMargin: 10; verticalCenter: parent.verticalCenter }
            visible: page.bluetooth && page.bluetooth.discovering
            text: qsTr("taranıyor…")
            color: page.appColor
            font { family: Theme.mono; pixelSize: 10 }
        }

        KToggle {
            id: powerSwitch
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            kind: "network"
            checked: page.bluetooth ? page.bluetooth.powered : false
            enabled: page.bluetooth ? (page.bluetooth.available && page.bluetooth.busyPath.length === 0) : false
            onToggled: (value) => { if (page.bluetooth) page.bluetooth.setPowered(value) }
        }
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 40
        visible: page.adapterMissing
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: qsTr("Bluetooth adaptörü bulunamadı")
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 12 }
    }

    Column {
        anchors.centerIn: parent
        width: parent.width - 40
        spacing: 6
        visible: page.adapterOff

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Bluetooth kapalı")
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 13; bold: true }
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Açmak için sağdaki anahtarı ya da Y'yi kullanın")
            color: Theme.muted
            wrapMode: Text.Wrap
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 40
        visible: page.listEmpty
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: page.bluetooth && page.bluetooth.discovering
              ? qsTr("Cihaz aranıyor…")
              : qsTr("Cihaz bulunamadı · taramak için Y'ye basın")
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 12 }
    }

    Flickable {
        id: listFlick
        anchors { left: parent.left; right: parent.right; top: headerRow.bottom; bottom: parent.bottom
                  leftMargin: 8; rightMargin: 8; topMargin: 6 }
        visible: page.bluetooth && page.bluetooth.available && page.bluetooth.powered
                 && page.devices.length > 0
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: listContent.implicitHeight + 8

        Column {
            id: listContent
            width: listFlick.width
            spacing: 2

            Repeater {
                model: page.devices

                delegate: Rectangle {
                    id: rowBox

                    required property int index
                    required property var modelData

                    readonly property bool selected: index === page.currentIndex
                    readonly property bool connectedRow: modelData && modelData.connected === true
                    readonly property bool pairedRow: modelData && modelData.paired === true
                    readonly property bool busyRow: page.bluetooth
                                                    && page.bluetooth.busyPath.length > 0
                                                    && page.bluetooth.busyPath === String(modelData ? modelData.path : "")
                    readonly property int batteryValue: modelData && modelData.battery !== undefined
                                                        ? Number(modelData.battery) : -1
                    readonly property string addressText: modelData && modelData.address !== undefined
                                                          ? String(modelData.address) : ""
                    readonly property string rawIconName: modelData && modelData.icon !== undefined
                                                          ? String(modelData.icon) : ""
                    // Unknown types fall back to the general Bluetooth icon.
                    readonly property string iconName: {
                        var n = rowBox.rawIconName
                        if (n === "audio" || n === "keyboard" || n === "mouse"
                                || n === "phone" || n === "computer"
                                || n === "gamepad" || n === "bluetooth")
                            return n
                        return "bluetooth"
                    }

                    width: listContent.width
                    height: 40
                    radius: 8
                    color: rowBox.selected ? page.appTint : "transparent"
                    border.width: 2
                    border.color: rowBox.selected ? page.appColor : "transparent"

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            page.selectIndex(rowBox.index)
                            page.activateRow(rowBox.modelData ? String(rowBox.modelData.path) : "")
                        }
                    }

                    KIcon {
                        id: devIcon
                        anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                        name: rowBox.iconName
                        color: rowBox.connectedRow ? Theme.ok
                               : (rowBox.pairedRow ? page.appColor : Theme.muted)
                        size: 16
                    }

                    Column {
                        anchors { left: devIcon.right; leftMargin: 9; right: chipArea.left; rightMargin: 6
                                  verticalCenter: parent.verticalCenter }
                        spacing: 1

                        Text {
                            width: parent.width
                            text: modelData ? String(modelData.name) : ""
                            color: Theme.text
                            elide: Text.ElideRight
                            font { family: Theme.mono; pixelSize: 13; bold: true }
                        }

                        Text {
                            width: parent.width
                            text: {
                                var parts = []
                                if (rowBox.addressText.length > 0)
                                    parts.push(rowBox.addressText)
                                if (rowBox.batteryValue >= 0)
                                    parts.push(qsTr("%%1").arg(rowBox.batteryValue))
                                return parts.join(" · ")
                            }
                            color: rowBox.busyRow ? page.appColor : Theme.muted
                            elide: Text.ElideRight
                            font { family: Theme.mono; pixelSize: 10 }
                        }
                    }

                    Item {
                        id: chipArea
                        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                        width: 64
                        height: parent.height

                        Rectangle {
                            visible: rowBox.connectedRow
                            anchors.centerIn: parent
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

                        Text {
                            visible: !rowBox.connectedRow && rowBox.pairedRow
                            anchors.centerIn: parent
                            text: qsTr("eşli")
                            color: page.appColor
                            font { family: Theme.mono; pixelSize: 10 }
                        }

                        Text {
                            visible: rowBox.busyRow
                            anchors.centerIn: parent
                            text: qsTr("…")
                            color: Theme.textSoft
                            font { family: Theme.mono; pixelSize: 12 }
                        }
                    }
                }
            }
        }
    }

    BluetoothPairDialog {
        id: pairDialog
        anchors.fill: parent
        visible: page.dialogOpen
        request: page.bluetooth ? page.bluetooth.request : ({})
        onAccepted: (text) => { if (page.bluetooth) page.bluetooth.answer(true, text) }
        onRejected: { if (page.bluetooth) page.bluetooth.answer(false, "") }
    }
}
