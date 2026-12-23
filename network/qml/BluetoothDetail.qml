import QtQuick
import Konsolos.Common

// Right column of the Bluetooth page: the selected device, where the sound goes, actions.
Rectangle {
    id: root

    property var device: null
    property AudioOutputs sound
    property bool discoverable: false
    // Index in `stops` while the keys are here, -1 while they are in the list.
    property int stop: -1

    signal action(string name)
    signal outputChosen(int id)

    readonly property color appColor: Theme.appColor("network")
    readonly property bool connected: !!root.device && root.device.connected === true
    readonly property bool paired: !!root.device && root.device.paired === true
    readonly property var output: {
        if (!root.device || !root.sound)
            return null
        return root.sound.outputs.find((o) => o.bluetooth && o.address === root.device.address) || null
    }
    // A choice is shown only when there is something to choose from.
    readonly property var outputs: root.sound && root.sound.outputs.length > 1 ? root.sound.outputs : []
    readonly property var buttons: {
        if (!root.device)
            return [{ "name": "discoverable", "label": root.discoverable ? qsTr("Görünürlüğü kapat") : qsTr("Görünür yap · 2 dk") }]
        if (!root.paired)
            return [{ "name": "pair", "label": qsTr("Eşle") }]
        return [{ "name": "toggle", "label": root.connected ? qsTr("Ayır") : qsTr("Bağlan") },
                { "name": "forget", "label": qsTr("Unut"), "danger": true }]
    }
    readonly property int stopCount: root.outputs.length + root.buttons.length
    readonly property var rows: {
        if (!root.device)
            return []
        const list = []
        const add = (label, value) => { if (value) list.push({ "label": label, "value": value }) }
        const d = root.device
        const o = root.output
        if (o && root.connected) {
            add(qsTr("Codec"), o.codec + (o.codec && o.rate > 0 ? qsTr(" · %1 kHz").arg(Number(o.rate / 1000).toLocaleString(Qt.locale(), "f", o.rate % 1000 ? 1 : 0)) : ""))
            add(qsTr("Profil"), o.profile === "a2dp-sink" ? qsTr("A2DP stereo")
                : o.profile.startsWith("headset") ? qsTr("Görüşme (HFP)") : o.profile)
            add(qsTr("Gecikme"), o.delay > 0 ? qsTr("≈ %1 ms").arg(o.delay) : qsTr("≈ 200 ms (tahmin)"))
        } else if (!root.connected && d.rssi) {
            add(qsTr("Sinyal"), qsTr("%1 dBm").arg(d.rssi))
        }
        add(qsTr("Durum"), root.connected ? qsTr("bağlı") : root.paired ? qsTr("eşli") : qsTr("eşlenmemiş"))
        add(qsTr("Adres"), d.address)
        return list
    }

    function activate() {
        if (root.stop < 0 || root.stop >= root.stopCount)
            return
        if (root.stop < root.outputs.length)
            root.outputChosen(root.outputs[root.stop].id)
        else
            root.action(root.buttons[root.stop - root.outputs.length].name)
    }

    color: Theme.panel

    Rectangle { width: 1; height: parent.height; color: Theme.divider }

    Column {
        anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 11; rightMargin: 10; topMargin: 9 }
        spacing: 6

        Text {
            width: parent.width
            text: root.device ? qsTr("SEÇİLİ · %1").arg(root.device.name) : qsTr("CİHAZ SEÇİLİ DEĞİL")
            color: Theme.muted
            elide: Text.ElideRight
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }

        Row {
            visible: root.connected && root.device.battery >= 0
            spacing: 2
            Repeater {
                model: 10
                Rectangle {
                    required property int index
                    readonly property int level: root.device ? root.device.battery : 0
                    anchors.verticalCenter: parent.verticalCenter
                    width: 13; height: 10; radius: 2
                    color: index * 10 < level ? (level <= 5 ? Theme.danger : level <= 15 ? Theme.accent : Theme.ok) : Theme.border
                }
            }
            Text {
                leftPadding: 5
                text: root.device ? qsTr("%%1").arg(root.device.battery) : ""
                color: Theme.text
                font { family: Theme.mono; pixelSize: 13; bold: true }
            }
        }

        Column {
            width: parent.width
            spacing: 4
            Repeater {
                model: root.rows
                Row {
                    id: infoRow
                    required property var modelData
                    width: parent.width
                    Text {
                        width: 62
                        text: infoRow.modelData.label
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                    Text {
                        width: infoRow.width - 62
                        text: infoRow.modelData.value
                        color: Theme.text
                        elide: Text.ElideRight
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                }
            }
        }

        Text {
            width: parent.width
            visible: !root.paired
            wrapMode: Text.Wrap
            text: root.device ? qsTr("Eşlenen cihaz bir dahaki sefere kendisi bağlanır.")
                              : qsTr("Cihazı eşleme kipine alın ve Y ile tarayın.")
            color: Theme.textSoft
            lineHeight: 1.2
            font { family: Theme.mono; pixelSize: 11 }
        }

        Text {
            visible: root.outputs.length > 0
            topPadding: 4
            text: qsTr("SES ÇIKIŞI")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }
        Repeater {
            model: root.outputs
            Rectangle {
                id: outputBox
                required property var modelData
                required property int index
                width: parent.width
                height: 32
                radius: 7
                color: modelData.current ? Theme.appTint("network") : "transparent"
                border { width: root.stop === index ? 2 : 1
                         color: root.stop === index ? Theme.text : modelData.current ? root.appColor : Theme.border }

                Rectangle {
                    id: dot
                    anchors { left: parent.left; leftMargin: 9; verticalCenter: parent.verticalCenter }
                    width: 13; height: 13; radius: 7
                    color: "transparent"
                    border { width: 2; color: outputBox.modelData.current ? root.appColor : Theme.muted }
                    Rectangle {
                        anchors.centerIn: parent
                        visible: outputBox.modelData.current
                        width: 5; height: 5; radius: 3
                        color: root.appColor
                    }
                }
                Column {
                    anchors { left: dot.right; leftMargin: 8; right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                    Text {
                        width: parent.width
                        text: outputBox.modelData.label
                        color: Theme.text
                        elide: Text.ElideRight
                        font { family: Theme.mono; pixelSize: 11; bold: true }
                    }
                    Text {
                        text: outputBox.modelData.bluetooth ? qsTr("Bluetooth") : qsTr("dahili")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 9 }
                    }
                }
                MouseArea { anchors.fill: parent; onClicked: root.outputChosen(outputBox.modelData.id) }
            }
        }
    }

    Row {
        id: buttonRow
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 11; rightMargin: 10; bottomMargin: 9 }
        spacing: 8
        Repeater {
            model: root.buttons
            Rectangle {
                id: button
                required property var modelData
                required property int index
                readonly property bool chosen: root.stop === root.outputs.length + index
                readonly property color tone: modelData.danger ? Theme.danger : Theme.border
                width: (buttonRow.width - 8 * (root.buttons.length - 1)) / root.buttons.length
                height: 30
                radius: 7
                color: modelData.name === "pair" ? root.appColor : "transparent"
                border { width: chosen ? 2 : 1; color: chosen ? Theme.text : tone }
                Text {
                    anchors.centerIn: parent
                    text: button.modelData.label
                    color: button.modelData.name === "pair" ? Theme.ink : button.modelData.danger ? Theme.danger : Theme.text
                    font { family: Theme.mono; pixelSize: 11; bold: true }
                }
                MouseArea { anchors.fill: parent; onClicked: root.action(button.modelData.name) }
            }
        }
    }
}
