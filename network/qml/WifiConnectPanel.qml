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

    function reset() {
        passwordField.text = ""
        passwordField.revealed = false
        root.autoConnect = true
        if (root.askSsid) {
            ssidField.text = ""
            ssidField.input.forceActiveFocus()
        } else {
            passwordField.input.forceActiveFocus()
        }
    }

    // The page is a focus scope: a hidden field that keeps the focus would go on taking the keys
    // (L, R and B are letters while a text field has the focus).
    onVisibleChanged: {
        if (root.visible) return
        ssidField.input.focus = false
        passwordField.input.focus = false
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
            onAccepted: root.submit()
        }

        KField {
            id: passwordField
            width: parent.width
            kind: "network"
            label: qsTr("Parola")
            password: true
            onAccepted: root.submit()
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
                        border.width: root.autoConnect ? 0 : 1
                        border.color: Theme.border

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
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }

            Rectangle {
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                width: 92
                height: 32
                radius: 7
                color: root.busy ? Theme.keycap : root.appColor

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
