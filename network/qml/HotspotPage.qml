import QtQuick
import Konsolos.Network
import Konsolos.Common

// The device as an access point: a name and a password, on and off. While it is on, the left
// side shows both large enough to be read out.
FocusScope {
    id: page

    property NetworkState net
    property bool opened: false
    property string current: "ssid"

    signal message(string text, string severity)
    signal closed()

    readonly property color appColor: Theme.appColor("network")
    readonly property bool typing: ssidField.input.activeFocus || passwordField.input.activeFocus
    readonly property var order: hotspot.running ? ["button"] : ["ssid", "password", "button"]
    readonly property string wifiName: page.net && page.net.activeInfo.ssid ? String(page.net.activeInfo.ssid) : ""
    // What the others reach through this device
    readonly property bool wired: {
        const devices = page.net ? page.net.devices : []
        return devices.some((d) => d.type === "ethernet" && d.active && String(d.gateway).length > 0)
    }

    readonly property var hints: {
        if (page.typing)
            return [
                { "key": "Enter", "label": qsTr("Sonraki") },
                { "key": "↑ ↓", "label": qsTr("Alan") },
                { "key": "Esc", "label": qsTr("Yazmayı bitir") }
            ]
        const list = []
        if (!hotspot.running)
            list.push({ "key": "↑ ↓", "label": qsTr("Seç") })
        list.push({ "key": "A", "label": page.current !== "button" ? qsTr("Yaz")
                                       : hotspot.running ? qsTr("Kapat") : qsTr("Aç") })
        list.push({ "key": "B", "label": qsTr("Geri") })
        return list
    }

    visible: page.opened

    Hotspot {
        id: hotspot
        onChanged: page.fill()
        onFinished: (ok, message) => page.message(message, ok ? "ok" : "error")
        onRunningChanged: {
            page.current = "button"
            page.focusCursor()
        }
    }
    Timer {
        // It can also be turned off from elsewhere.
        interval: 4000
        running: page.opened && !hotspot.busy
        repeat: true
        onTriggered: hotspot.load()
    }

    // The form follows what was used last time until something is typed into it.
    property bool touched: false
    function fill() {
        if (page.touched || hotspot.running)
            return
        if (hotspot.ssid.length > 0)
            ssidField.text = hotspot.ssid
        if (hotspot.password.length > 0)
            passwordField.text = hotspot.password
    }

    function open() {
        page.touched = false
        ssidField.text = system.hostName
        passwordField.text = hotspot.newPassword()
        page.current = hotspot.running ? "button" : "ssid"
        page.opened = true
        hotspot.load()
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

    function focusCursor() {
        if (page.opened)
            cursor.forceActiveFocus()
    }

    function field(name) {
        return name === "ssid" ? ssidField : name === "password" ? passwordField : null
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
        if (target) {
            target.input.forceActiveFocus()
        } else if (!hotspot.busy) {
            if (hotspot.running)
                hotspot.stop()
            else if (page.wifiName.length > 0)
                question.open()
            else
                page.start()
        }
    }

    function start() {
        if (page.net && !page.net.wirelessEnabled) {
            page.message(qsTr("Önce Wi-Fi'yi açın"), "error")
            return
        }
        hotspot.start(page.net ? page.net.wifiDevice : "", ssidField.text, passwordField.text)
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
        event.accepted = true
    }

    component FormField: KField {
        id: formField
        property string name
        kind: "network"
        width: parent ? parent.width : 0
        selected: page.current === formField.name && !formField.input.activeFocus
        onAccepted: page.move(1)
        onEdited: page.touched = true
        input.onActiveFocusChanged: if (formField.input.activeFocus) page.current = formField.name
    }

    component BigLine: Column {
        id: line
        property string label
        property string value
        width: parent ? parent.width : 0
        spacing: 2

        Text {
            text: line.label
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
        Text {
            width: parent.width
            text: line.value
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
            color: Theme.text
            font { family: Theme.mono; pixelSize: 20; bold: true }
        }
    }

    SystemInfo { id: system }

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

    Column {
        anchors { left: parent.left; right: side.left; top: parent.top; margins: 14; topMargin: 10 }
        spacing: 12

        Text {
            text: hotspot.running ? qsTr("ERİŞİM NOKTASI AÇIK") : qsTr("ERİŞİM NOKTASI")
            color: hotspot.running ? page.appColor : Theme.muted
            font { family: Theme.mono; pixelSize: 11; letterSpacing: 0.5; bold: hotspot.running }
        }

        BigLine {
            visible: hotspot.running
            label: qsTr("Ağ adı")
            value: hotspot.ssid
        }
        BigLine {
            visible: hotspot.running
            label: qsTr("Parola")
            value: hotspot.password
        }

        FormField {
            id: ssidField
            name: "ssid"
            visible: !hotspot.running
            readOnly: hotspot.busy
            label: qsTr("Ağ adı")
        }
        FormField {
            id: passwordField
            name: "password"
            visible: !hotspot.running
            readOnly: hotspot.busy
            label: qsTr("Parola (en az 8 karakter)")
        }

        Rectangle {
            id: button
            readonly property bool selected: page.current === "button"
            width: parent.width
            height: 34
            radius: 7
            color: button.selected ? page.appColor : "transparent"
            border.width: button.selected ? 0 : 1
            border.color: Theme.border

            Text {
                anchors.centerIn: parent
                text: hotspot.busy ? qsTr("bekleyin…") : hotspot.running ? qsTr("Kapat") : qsTr("Aç")
                color: button.selected ? Theme.ink : Theme.textSoft
                font { family: Theme.mono; pixelSize: 12; bold: button.selected }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: { page.current = "button"; page.focusCursor(); page.activate() }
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

        Text {
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14; topMargin: 10 }
            wrapMode: Text.Wrap
            lineHeight: 1.25
            text: qsTr("Telefon ve bilgisayarlar Wi-Fi ile bu cihaza bağlanır. Cihazın onlardaki adresi 10.42.0.1'dir.")
                  + "\n\n"
                  + (page.wired ? qsTr("İnternet kablodan paylaşılır.")
                                : qsTr("Kablo takılı olmadığından internet yok; bağlananlar yalnız bu cihaza ulaşır."))
                  + "\n\n"
                  + qsTr("Açıkken cihaz başka bir Wi-Fi ağına bağlı kalamaz. Kapatınca eski ağına döner. Yeniden başlatınca kapalıdır.")
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 12 }
        }
    }

    KActionSheet {
        id: question
        z: 5
        anchors.fill: parent
        kind: "network"
        title: qsTr("%1 bağlantısı kesilecek").arg(page.wifiName)
        model: [{ "label": qsTr("Erişim noktasını aç"), "icon": "" }, { "label": qsTr("Vazgeç"), "icon": "" }]
        onTriggered: (index) => {
            question.close()
            if (index === 0)
                page.start()
        }
        onClosed: page.focusCursor()
    }
}
