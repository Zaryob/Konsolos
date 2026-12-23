import QtQuick
import Konsolos.Common

// Pairing, on top of the page: the steps while BlueZ works, a code to compare or to type.
FocusScope {
    id: root

    property var request: ({})
    property string step: ""       // BluetoothState.pairingStep
    property var device: null

    readonly property string kind: root.request.kind || ""
    readonly property string deviceName: root.request.deviceName || (root.device ? root.device.name : "")
    readonly property string code: root.request.code || ""
    readonly property int entered: root.request.entered || 0
    readonly property bool asks: root.kind === "confirm" || root.kind === "authorize"
    readonly property bool types: root.kind === "pin" || root.kind === "passkey"
    readonly property color appColor: Theme.appColor("network")

    property int seconds: 0

    readonly property var hints: root.kind === "confirm"
        ? [{ "key": "A", "label": qsTr("Eşleşiyor") }, { "key": "X", "label": qsTr("Farklı") }, { "key": "B", "label": qsTr("Vazgeç") }]
        : root.kind === "authorize"
        ? [{ "key": "A", "label": qsTr("İzin ver") }, { "key": "B", "label": qsTr("Vazgeç") }]
        : root.types ? [{ "key": "Enter", "label": qsTr("Gönder") }, { "key": "Esc", "label": qsTr("Vazgeç") }]
        : [{ "key": "B", "label": qsTr("Vazgeç") }]

    signal accepted(string text)
    signal rejected()
    signal canceled()

    visible: false

    function reset() {
        if (root.types) {
            // Most headsets that ask for a PIN want 0000.
            field.text = root.kind === "pin" ? "0000" : ""
            field.selectAll()
            field.forceActiveFocus()
        } else {
            field.focus = false
            root.forceActiveFocus()
        }
    }

    onVisibleChanged: {
        root.seconds = 0
        if (root.visible)
            root.reset()
        else
            root.focus = false
    }
    // Later: the properties that follow the kind have not changed yet here.
    onKindChanged: if (root.visible) Qt.callLater(root.reset)

    Timer {
        interval: 1000; repeat: true
        running: root.visible
        onTriggered: ++root.seconds
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            root.canceled()
            event.accepted = true
        } else if (root.asks && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
            root.accepted("")
            event.accepted = true
        } else if (root.kind === "confirm" && event.key === Qt.Key_X) {
            root.rejected()
            event.accepted = true
        }
    }

    component DialogButton: Rectangle {
        id: button
        property string label
        property bool primary: false
        signal clicked()
        height: 32
        radius: 7
        color: button.primary ? root.appColor : "transparent"
        border { width: button.primary ? 0 : 1; color: Theme.border }
        Text {
            anchors.centerIn: parent
            text: button.label
            color: button.primary ? Theme.ink : Theme.text
            font { family: Theme.mono; pixelSize: 12; bold: button.primary }
        }
        MouseArea { anchors.fill: parent; onClicked: button.clicked() }
    }

    component Step: Row {
        id: stepRow
        property int number
        property string title
        property string text
        property int state: 0      // 0 waiting, 1 working, 2 done
        spacing: 12
        opacity: stepRow.state === 0 ? 0.55 : 1

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 20; height: 20; radius: 10
            color: "transparent"
            border { width: 2; color: stepRow.state === 2 ? Theme.ok : stepRow.state === 1 ? root.appColor : Theme.muted }
            Text {
                anchors.centerIn: parent
                text: stepRow.state === 2 ? "✓" : stepRow.number
                color: stepRow.state === 2 ? Theme.ok : stepRow.state === 1 ? root.appColor : Theme.muted
                font { family: Theme.mono; pixelSize: 10; bold: true }
            }
            SequentialAnimation on opacity {
                running: stepRow.state === 1 && root.visible
                loops: Animation.Infinite
                alwaysRunToEnd: true
                NumberAnimation { to: 0.35; duration: 500 }
                NumberAnimation { to: 1; duration: 500 }
            }
        }
        Column {
            Text { text: stepRow.title; color: Theme.text; font { family: Theme.mono; pixelSize: 12; bold: true } }
            Text { text: stepRow.text; color: Theme.muted; font { family: Theme.mono; pixelSize: 10 } }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim

        MouseArea { anchors.fill: parent }

        Rectangle {
            anchors.centerIn: parent
            width: 420
            height: content.implicitHeight + 32
            radius: 12
            color: Theme.sheetBg
            border { width: 1; color: root.appColor }

            Column {
                id: content
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
                spacing: 12

                Item {
                    width: parent.width
                    height: 36

                    Rectangle {
                        id: badge
                        width: 36; height: 36; radius: 8
                        color: Theme.appTint("network")
                        KIcon {
                            anchors.centerIn: parent
                            size: 18
                            name: root.device && root.device.icon !== "other" ? root.device.icon : "bluetooth"
                            color: root.appColor
                        }
                    }
                    Column {
                        anchors { left: badge.right; leftMargin: 12; right: clock.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                        spacing: 3
                        Text {
                            width: parent.width
                            text: root.kind === "" ? qsTr("%1 eşleniyor").arg(root.deviceName)
                                : root.deviceName || qsTr("Bluetooth cihazı")
                            color: Theme.text
                            elide: Text.ElideRight
                            font { family: Theme.mono; pixelSize: 14; bold: true }
                        }
                        Text {
                            width: parent.width
                            text: root.kind === "confirm" ? qsTr("Bu kod öteki ekranda da görünüyor mu?")
                                : root.kind === "display" ? qsTr("Bu kodu cihazda yazıp Enter'a basın")
                                : root.kind === "authorize" ? qsTr("Bu cihaz bağlanmak istiyor")
                                : root.kind === "pin" ? qsTr("PIN istiyor · eski kulaklıklarda çoğunlukla 0000")
                                : root.kind === "passkey" ? qsTr("Cihazda görünen kodu yazın")
                                : qsTr("Cihaz kod istemedi")
                            color: Theme.muted
                            elide: Text.ElideRight
                            font { family: Theme.mono; pixelSize: 10 }
                        }
                    }
                    Text {
                        id: clock
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                        text: Math.floor(root.seconds / 60) + ":" + String(root.seconds % 60).padStart(2, "0")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: Theme.divider }

                Column {
                    visible: root.kind === ""
                    spacing: 10
                    Step { number: 1; state: 2; title: qsTr("Bulundu"); text: root.device && root.device.rssi ? qsTr("%1 dBm").arg(root.device.rssi) : "" }
                    Step { number: 2; state: root.step === "pairing" ? 1 : 2; title: qsTr("Eşleniyor"); text: qsTr("anahtar alışverişi") }
                    Step { number: 3; state: root.step === "pairing" ? 0 : 2; title: qsTr("Güvenilir yapılıyor"); text: qsTr("bir dahaki sefere kendisi bağlanır") }
                    Step { number: 4; state: root.step === "connecting" ? 1 : 0
                           title: root.device && root.device.audio ? qsTr("Ses bağlanıyor") : qsTr("Bağlanıyor")
                           text: root.device && root.device.audio ? qsTr("ses çıkışı bu cihaza geçer") : "" }
                }
                Text {
                    visible: root.kind === "" && root.seconds >= 6
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("Uzun sürerse cihazı eşleme kipine alın (çoğunda güç tuşuna 5 sn basılır).")
                    color: Theme.accent
                    font { family: Theme.mono; pixelSize: 10 }
                }

                Row {
                    visible: root.code.length > 0
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 6
                    Repeater {
                        model: root.code.split("")
                        Rectangle {
                            id: digit
                            required property string modelData
                            required property int index
                            width: Math.min(40, 380 / root.code.length - 6); height: 48; radius: 7
                            color: Theme.panel
                            border { width: 1; color: root.kind === "display" && index < root.entered ? Theme.ok : Theme.border }
                            Text {
                                anchors.centerIn: parent
                                text: digit.modelData
                                color: root.appColor
                                font { family: Theme.mono; pixelSize: root.code.length > 8 ? 14 : 26; bold: true }
                            }
                        }
                    }
                }

                Rectangle {
                    visible: root.types
                    width: parent.width
                    height: 34
                    radius: 7
                    color: Theme.panel
                    border { width: 2; color: field.activeFocus ? root.appColor : Theme.border }
                    TextInput {
                        id: field
                        anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
                        verticalAlignment: TextInput.AlignVCenter
                        color: Theme.text
                        selectionColor: root.appColor
                        selectedTextColor: Theme.bg
                        font { family: Theme.mono; pixelSize: 16; letterSpacing: 4 }
                        maximumLength: root.kind === "passkey" ? 6 : 16
                        inputMethodHints: root.kind === "passkey" ? Qt.ImhDigitsOnly : Qt.ImhNone
                        onAccepted: root.accepted(field.text)
                    }
                }

                Row {
                    spacing: 8
                    DialogButton {
                        visible: root.asks || root.types
                        width: 186
                        primary: true
                        label: root.kind === "confirm" ? qsTr("Eşleşiyor") : root.kind === "authorize" ? qsTr("İzin ver") : qsTr("Gönder")
                        onClicked: root.accepted(root.types ? field.text : "")
                    }
                    DialogButton {
                        width: root.asks || root.types ? 186 : 120
                        label: root.kind === "confirm" ? qsTr("Farklı") : qsTr("Vazgeç")
                        onClicked: root.kind === "confirm" ? root.rejected() : root.canceled()
                    }
                }
            }
        }
    }
}
