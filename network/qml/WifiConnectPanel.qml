import QtQuick
import Konsolos.Network
import Konsolos.Common

// Inline password panel; for a hidden network it also shows the SSID field.
Rectangle {
    id: root

    property string ssid
    property bool askSsid: false
    property bool busy: false
    property bool autoConnect: true

    signal submitted(string ssid, string password, bool autoConnect)
    signal cancelled()

    readonly property color appColor: Theme.appColor("network")

    implicitHeight: layout.implicitHeight + 18
    radius: 9
    color: Theme.panel
    border.width: 1
    border.color: Theme.border

    // What the arrow keys are on: "ssid", "password", "auto", "cancel" or "connect". While a field
    // is being typed into, A and B are letters; everywhere else they act.
    property string current: "password"
    readonly property bool typing: ssidField.input.activeFocus || passwordField.input.activeFocus
    readonly property var hints: root.typing
        ? [ { "key": "Enter", "label": root.current === "ssid" ? qsTr("Sonraki") : qsTr("Bağlan") },
            { "key": "↓", "label": qsTr("Düğmeler") },
            { "key": "Esc", "label": qsTr("Kapat") } ]
        : [ { "key": "✛", "label": qsTr("Seç") },
            { "key": "A", "label": root.current === "auto" ? qsTr("Değiştir")
                                   : root.current === "cancel" ? qsTr("Vazgeç")
                                   : root.current === "connect" ? qsTr("Bağlan") : qsTr("Yaz") },
            { "key": "B", "label": qsTr("Kapat") } ]

    function reset() {
        passwordField.text = ""
        passwordField.revealed = false
        root.autoConnect = true
        if (root.askSsid) {
            // Nothing is typed until A is pressed, so B still closes the panel.
            ssidField.text = ""
            root.select("ssid")
        } else {
            passwordField.input.forceActiveFocus()
        }
    }

    function select(name) {
        root.current = name
        cursor.forceActiveFocus()
    }

    function move(delta) {
        const order = root.askSsid ? ["ssid", "password", "auto"] : ["password", "auto"]
        const last = root.current === "cancel" || root.current === "connect"
        const index = (last ? order.length : order.indexOf(root.current)) + delta
        if (index < 0 || index > order.length)
            return
        root.select(index === order.length ? "connect" : order[index])
    }

    function activate() {
        if (root.current === "ssid")
            ssidField.input.forceActiveFocus()
        else if (root.current === "password")
            passwordField.input.forceActiveFocus()
        else if (root.current === "auto")
            root.autoConnect = !root.autoConnect
        else if (root.current === "cancel")
            root.cancelled()
        else
            root.submit()
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape)
            root.cancelled()
        else if (event.key === Qt.Key_Up)
            root.move(-1)
        else if (event.key === Qt.Key_Down)
            root.move(1)
        else if (root.typing)
            return
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
            root.activate()
        else if (event.key === Qt.Key_Left && root.current === "connect")
            root.current = "cancel"
        else if (event.key === Qt.Key_Right && root.current === "cancel")
            root.current = "connect"
        event.accepted = true
    }

    Item { id: cursor }

    // The page is a focus scope: a hidden field that keeps the focus would go on taking the keys
    // (L, R and B are letters while a text field has the focus).
    onVisibleChanged: {
        if (root.visible) return
        ssidField.input.focus = false
        passwordField.input.focus = false
        cursor.focus = false
    }

    function currentSsid() {
        return root.askSsid ? ssidField.text : root.ssid
    }

    function submit() {
        if (root.busy)
            return
        const name = root.currentSsid()
        if (!name || name.length === 0)
            return
        root.submitted(name, passwordField.text, root.autoConnect)
    }

    Column {
        id: layout
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 9 }
        spacing: 8

        KField {
            id: ssidField
            visible: root.askSsid
            width: parent.width
            kind: "network"
            label: qsTr("Ağ adı")
            placeholder: qsTr("SSID")
            selected: root.current === "ssid" && !root.typing
            onAccepted: passwordField.input.forceActiveFocus()
            input.onActiveFocusChanged: if (ssidField.input.activeFocus) root.current = "ssid"
        }

        KField {
            id: passwordField
            width: parent.width
            kind: "network"
            label: qsTr("Parola")
            password: true
            selected: root.current === "password" && !root.typing
            onAccepted: root.submit()
            input.onActiveFocusChanged: if (passwordField.input.activeFocus) root.current = "password"
        }

        Item {
            width: parent.width
            height: 32

            Row {
                anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                spacing: 8

                Item {
                    width: 16
                    height: 16

                    Rectangle {
                        anchors.fill: parent
                        radius: 4
                        color: root.autoConnect ? root.appColor : "transparent"
                        border.width: root.current === "auto" ? 2 : root.autoConnect ? 0 : 1
                        border.color: root.current === "auto" ? Theme.text : Theme.border

                        Text {
                            anchors.centerIn: parent
                            visible: root.autoConnect
                            text: "✓"
                            color: Theme.ink
                            font { family: Theme.mono; pixelSize: 11; bold: true }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.autoConnect = !root.autoConnect
                    }
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Otomatik bağlan")
                    color: root.current === "auto" ? Theme.text : Theme.textSoft
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }

            Rectangle {
                anchors { right: connectButton.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                width: 78
                height: 32
                radius: 7
                color: "transparent"
                border.width: root.current === "cancel" ? 2 : 1
                border.color: root.current === "cancel" ? root.appColor : Theme.border

                Text {
                    anchors.centerIn: parent
                    text: qsTr("Vazgeç")
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: root.cancelled()
                }
            }

            Rectangle {
                id: connectButton
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                width: 92
                height: 32
                radius: 7
                color: root.busy ? Theme.keycap : root.appColor
                border.width: root.current === "connect" ? 2 : 0
                border.color: Theme.text

                Text {
                    anchors.centerIn: parent
                    text: root.busy ? qsTr("bağlanıyor…") : qsTr("Bağlan")
                    color: root.busy ? Theme.muted : Theme.ink
                    font { family: Theme.mono; pixelSize: 12; bold: true }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: root.submit()
                }
            }
        }
    }
}
