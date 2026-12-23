import QtQuick
import Konsolos.Network
import Konsolos.Common

// The settings of one interface: a fixed or an automatic IPv4 address, and VLANs on a wired one.
// The left side has the form, the right side what the interface has now.
FocusScope {
    id: page

    property string interfaceName: ""
    property bool wired: false
    property bool opened: false
    property bool manual: false
    property string current: "method"

    signal message(string text, string severity)
    signal closed()

    readonly property color appColor: Theme.appColor("network")
    readonly property color appTint: Theme.appTint("network")
    readonly property bool typing: addressField.input.activeFocus || gatewayField.input.activeFocus
                                   || dnsField.input.activeFocus || vlanIdField.input.activeFocus
                                   || vlanAddressField.input.activeFocus
    readonly property var info: config.details
    readonly property bool connected: !!page.info.profile

    readonly property var order: {
        const list = []
        if (page.connected) {
            list.push("method")
            if (page.manual)
                list.push("address", "gateway", "dns")
            list.push("apply")
        }
        if (page.wired) {
            for (let i = 0; i < config.vlans.length; ++i)
                list.push("vlan:" + i)
            list.push("vlanId", "vlanAddress", "vlanAdd")
        }
        return list
    }

    readonly property var hints: {
        if (page.typing)
            return [
                { "key": "Enter", "label": qsTr("Sonraki") },
                { "key": "↑ ↓", "label": qsTr("Alan") },
                { "key": "Esc", "label": qsTr("Yazmayı bitir") }
            ]
        const list = [{ "key": "↑ ↓", "label": qsTr("Seç") }]
        if (page.current === "method")
            list.push({ "key": "◀ ▶", "label": qsTr("Değiştir") })
        else if (page.current.indexOf("vlan:") === 0)
            list.push({ "key": "X", "label": qsTr("Sil") })
        else if (page.current === "apply")
            list.push({ "key": "A", "label": qsTr("Uygula") })
        else if (page.current === "vlanAdd")
            list.push({ "key": "A", "label": qsTr("Ekle") })
        else if (page.current.length > 0)
            list.push({ "key": "A", "label": qsTr("Yaz") })
        list.push({ "key": "B", "label": qsTr("Geri") })
        return list
    }

    visible: page.opened

    NetworkConfig {
        id: config
        property bool filled: false

        onChanged: {
            // The form follows the interface until something has been typed into it.
            if (!config.filled && config.details.known === true) {
                config.filled = true
                page.fill()
            }
            if (page.order.indexOf(page.current) < 0)
                page.current = page.order.length > 0 ? page.order[0] : ""
        }
        onFinished: (ok, message) => page.message(message, ok ? "ok" : "error")
    }

    function open(name, wired) {
        page.interfaceName = name
        page.wired = wired
        page.manual = false
        page.current = "method"
        config.filled = false
        vlanIdField.text = ""
        vlanAddressField.text = ""
        page.opened = true
        config.load(name)
        page.focusCursor()
    }

    function close() {
        if (!page.opened)
            return
        page.opened = false
        page.closed()
    }

    // True if something was closed.
    function back() {
        if (!page.opened)
            return false
        if (question.opened)
            question.close()
        else if (page.typing)
            page.focusCursor()
        else
            page.close()
        return true
    }

    function fill() {
        page.manual = config.details.manual === true
        addressField.text = (config.details.addresses || [])[0] || ""
        gatewayField.text = config.details.gateway || ""
        dnsField.text = (config.details.dns || []).join(", ")
    }

    function focusCursor() {
        cursor.forceActiveFocus()
    }

    function field(name) {
        return ({ "address": addressField, "gateway": gatewayField, "dns": dnsField,
                  "vlanId": vlanIdField, "vlanAddress": vlanAddressField })[name] || null
    }

    function rowItem(name) {
        if (name.indexOf("vlan:") === 0)
            return vlanRows.itemAt(Number(name.substring(5)))
        return page.field(name) || ({ "method": methodRow, "apply": applyButton, "vlanAdd": addButton })[name] || null
    }

    function move(delta) {
        const typed = page.typing
        const index = page.order.indexOf(page.current) + delta
        if (index < 0 || index >= page.order.length)
            return
        page.current = page.order[index]
        const next = page.field(page.current)
        if (typed && next)
            next.input.forceActiveFocus()
        else
            page.focusCursor()
    }

    function activate() {
        const target = page.field(page.current)
        if (target)
            target.input.forceActiveFocus()
        else if (page.current === "method")
            page.manual = !page.manual
        else if (page.current === "apply")
            page.apply()
        else if (page.current === "vlanAdd")
            page.addVlan()
        else if (page.current.indexOf("vlan:") === 0)
            page.askRemove()
    }

    function apply() {
        if (config.busy)
            return
        if (page.manual)
            config.setManual(addressField.text, gatewayField.text, dnsField.text)
        else
            config.setAutomatic()
    }

    function addVlan() {
        if (!config.busy)
            config.addVlan(Number(vlanIdField.text) || 0, vlanAddressField.text)
    }

    function askRemove() {
        const vlan = config.vlans[Number(page.current.substring(5))]
        if (!vlan || config.busy)
            return
        question.uuid = vlan.uuid
        question.title = qsTr("VLAN %1 silinsin mi?").arg(vlan.id)
        question.open()
    }

    onCurrentChanged: Qt.callLater(page.showCurrent)

    function showCurrent() {
        const item = page.rowItem(page.current)
        if (!item)
            return
        const top = item.mapToItem(form, 0, 0).y
        const end = Math.max(0, flick.contentHeight - flick.height)
        if (page.order.indexOf(page.current) === 0)
            flick.contentY = 0
        else if (top - 6 < flick.contentY)
            flick.contentY = Math.max(0, top - 6)
        else if (top + item.height + 6 > flick.contentY + flick.height)
            flick.contentY = Math.min(end, top + item.height + 6 - flick.height)
    }

    function infoRows() {
        const d = page.info
        const rows = [
            { "label": qsTr("Bağlantı"), "value": d.profile || "" },
            { "label": "IPv4", "value": (d.addresses || []).join("\n") },
            { "label": qsTr("Ağ geç."), "value": d.gateway || "" },
            { "label": "DNS", "value": (d.dns || []).join("\n") },
            { "label": "IPv6", "value": (d.addresses6 || []).join("\n") },
            { "label": "DHCP", "value": d.server || "" },
            { "label": qsTr("Kira sonu"), "value": d.lease || "" },
            { "label": "MAC", "value": d.mac || "" },
            { "label": "MTU", "value": d.mtu || "" },
            { "label": qsTr("Sürücü"), "value": d.driver || "" }
        ]
        return rows.filter((row) => row.value.length > 0)
    }

    Keys.onPressed: (event) => {
        if (question.opened)
            return
        if (event.key === Qt.Key_Up)
            page.move(-1)
        else if (event.key === Qt.Key_Down)
            page.move(1)
        else if (event.key === Qt.Key_Escape)
            page.back()
        else if (page.typing)
            return
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
            page.activate()
        else if ((event.key === Qt.Key_Left || event.key === Qt.Key_Right) && page.current === "method")
            page.manual = event.key === Qt.Key_Right
        else if (event.key === Qt.Key_X && page.current.indexOf("vlan:") === 0)
            page.askRemove()
        event.accepted = true
    }

    component PushButton: Rectangle {
        id: button
        property string text
        property bool selected: false
        signal clicked()

        height: 34
        radius: 7
        color: button.selected ? page.appColor : "transparent"
        border.width: button.selected ? 0 : 1
        border.color: Theme.border

        Text {
            anchors.centerIn: parent
            text: button.text
            color: button.selected ? Theme.ink : Theme.textSoft
            font { family: Theme.mono; pixelSize: 12; bold: button.selected }
        }
        MouseArea {
            anchors.fill: parent
            onClicked: button.clicked()
        }
    }

    component FormField: KField {
        id: formField
        property string name
        kind: "network"
        width: parent ? parent.width : 0
        selected: page.current === formField.name && !formField.input.activeFocus
        onAccepted: page.move(1)
        input.onActiveFocusChanged: if (formField.input.activeFocus) page.current = formField.name
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.bg
        // The page below must not get the touches.
        MouseArea { anchors.fill: parent }
    }

    Item {
        id: cursor
        focus: true
    }

    Flickable {
        id: flick
        anchors { left: parent.left; right: side.left; top: parent.top; bottom: parent.bottom
                  leftMargin: 14; rightMargin: 14 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: form.implicitHeight + 12

        Column {
            id: form
            width: flick.width
            topPadding: 10
            spacing: 8

            Text {
                text: qsTr("%1 · BAĞLANTI AYARLARI").arg(page.interfaceName)
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
            }

            Text {
                visible: !page.connected
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("Bağlantı yok. Adres ayarı, bağlanınca burada değiştirilir.")
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 12 }
            }

            Rectangle {
                id: methodRow
                visible: page.connected
                width: parent.width
                height: 36
                radius: 8
                color: page.current === "method" ? page.appTint : "transparent"
                border.width: page.current === "method" ? 2 : 1
                border.color: page.current === "method" ? page.appColor : Theme.border

                Text {
                    anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                    text: qsTr("IPv4 adresi")
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 12 }
                }
                Text {
                    anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                    text: page.manual ? qsTr("◀ Elle ▶") : qsTr("◀ Otomatik ▶")
                    color: page.appColor
                    font { family: Theme.mono; pixelSize: 12; bold: true }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        page.current = "method"
                        page.focusCursor()
                        page.manual = !page.manual
                    }
                }
            }

            FormField {
                id: addressField
                name: "address"
                visible: page.connected && page.manual
                label: qsTr("Adres / önek")
                placeholder: "192.168.1.50/24"
            }
            FormField {
                id: gatewayField
                name: "gateway"
                visible: page.connected && page.manual
                label: qsTr("Ağ geçidi")
                placeholder: "192.168.1.1"
            }
            FormField {
                id: dnsField
                name: "dns"
                visible: page.connected && page.manual
                label: "DNS"
                placeholder: "1.1.1.1, 8.8.8.8"
            }

            PushButton {
                id: applyButton
                visible: page.connected
                width: parent.width
                text: config.busy ? qsTr("uygulanıyor…") : qsTr("Uygula")
                selected: page.current === "apply"
                onClicked: { page.current = "apply"; page.focusCursor(); page.apply() }
            }

            Text {
                visible: page.wired
                topPadding: 8
                text: "VLAN"
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
            }

            Column {
                visible: page.wired && config.vlans.length > 0
                width: parent.width
                spacing: 4

                Repeater {
                    id: vlanRows
                    model: page.wired ? config.vlans : []

                    delegate: Rectangle {
                        id: vlanRow
                        required property int index
                        required property var modelData
                        readonly property bool selected: page.current === "vlan:" + vlanRow.index

                        width: form.width
                        height: 34
                        radius: 8
                        color: vlanRow.selected ? page.appTint : Theme.panel
                        border.width: vlanRow.selected ? 2 : 1
                        border.color: vlanRow.selected ? page.appColor : Theme.border

                        Text {
                            anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                            text: "VLAN " + vlanRow.modelData.id
                            color: Theme.text
                            font { family: Theme.mono; pixelSize: 12; bold: true }
                        }
                        Text {
                            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                            text: (vlanRow.modelData.address || "DHCP") + " · "
                                  + (vlanRow.modelData.up ? qsTr("açık") : qsTr("kablo bekliyor"))
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                page.current = "vlan:" + vlanRow.index
                                page.focusCursor()
                                page.askRemove()
                            }
                        }
                    }
                }
            }

            FormField {
                id: vlanIdField
                name: "vlanId"
                visible: page.wired
                label: qsTr("Yeni VLAN numarası (1–4094)")
                placeholder: "20"
            }
            FormField {
                id: vlanAddressField
                name: "vlanAddress"
                visible: page.wired
                label: qsTr("Adres / önek (boşsa DHCP)")
                placeholder: "10.0.20.5/24"
            }
            PushButton {
                id: addButton
                visible: page.wired
                width: parent.width
                text: qsTr("VLAN ekle")
                selected: page.current === "vlanAdd"
                onClicked: { page.current = "vlanAdd"; page.focusCursor(); page.addVlan() }
            }
        }
    }

    Rectangle {
        id: side
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: 250
        color: Theme.bar

        Rectangle {
            anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
            width: 1
            color: Theme.divider
        }

        Column {
            anchors { fill: parent; margins: 10 }
            spacing: 5

            Text {
                text: qsTr("ŞU AN")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5 }
            }

            Repeater {
                model: page.opened ? page.infoRows() : []

                delegate: Row {
                    id: infoRow
                    required property var modelData
                    width: parent.width
                    spacing: 6

                    Text {
                        width: 66
                        text: infoRow.modelData.label
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                    Text {
                        width: parent.width - 72
                        text: infoRow.modelData.value
                        color: Theme.text
                        wrapMode: Text.WrapAnywhere
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                }
            }
        }
    }

    KActionSheet {
        id: question
        property string uuid
        z: 5
        anchors.fill: parent
        kind: "network"
        model: [{ "label": qsTr("Sil"), "icon": "" }, { "label": qsTr("Vazgeç"), "icon": "" }]
        onTriggered: (index) => {
            question.close()
            if (index === 0)
                config.removeVlan(question.uuid)
        }
        onClosed: page.focusCursor()
    }
}
