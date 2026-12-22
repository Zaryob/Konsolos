import QtQuick
import QtQuick.Layouts
import Konsolos.Common

// Form for adding or editing a server; its fields are built on KField.
FocusScope {
    id: form

    property var servers: null
    property var tools: null
    property bool opened: false
    property string editAlias: ""
    property bool readOnly: false

    property int fieldIndex: 0
    property int authMode: 0

    property int pickerField: -1
    property string pickerTitle: ""
    property var pickerModel: []

    readonly property bool canTest: form.editAlias.length > 0 && !form.readOnly && form.tools !== null

    signal closed()
    signal message(string text, string severity)
    signal terminalRequested(string command)

    visible: opened
    enabled: opened

    // Header: "group / name", or only the name without a group.
    function breadcrumb() {
        const group = groupField.text.trim()
        const name = nameField.text.trim()
        const alias = name.length > 0 ? name : qsTr("yeni")
        return group.length > 0 ? group + " / " + alias : alias
    }

    function fieldAt(index) {
        switch (index) {
        case 0: return nameField
        case 1: return groupField
        case 2: return userField
        case 3: return hostField
        case 4: return portField
        case 6: return keyField
        case 7: return jumpField
        case 8: return commandField
        case 9: return forwardField
        }
        return null
    }

    // The index of the text field with focus, otherwise the selected row.
    function currentIndex() {
        for (var i = 0; i < 13; ++i) {
            const field = form.fieldAt(i)
            if (field && field.input.activeFocus)
                return i
        }
        return form.fieldIndex
    }

    function fieldHasPicker(index) {
        if (form.readOnly)
            return false
        if (index === 1 || index === 7)
            return true
        if (index === 6)
            return form.authMode !== 2
        return false
    }

    function load(data) {
        const info = data ? data : ({})
        const isNew = info.alias === undefined

        nameField.text = info.alias !== undefined ? String(info.alias) : ""
        groupField.text = info.group !== undefined ? String(info.group) : ""
        userField.text = info.user !== undefined ? String(info.user) : ""
        hostField.text = info.hostName !== undefined ? String(info.hostName) : ""
        portField.text = info.port !== undefined ? String(info.port) : "22"
        jumpField.text = info.proxyJump !== undefined ? String(info.proxyJump) : ""
        commandField.text = info.remoteCommand !== undefined ? String(info.remoteCommand) : ""
        forwardField.text = info.forwards !== undefined ? String(info.forwards) : ""

        if (isNew) {
            // New entry: the first key if there is one, otherwise password.
            const keys = form.servers ? form.servers.keyFiles() : []
            if (keys && keys.length > 0) {
                form.authMode = 0
                keyField.text = String(keys[0])
            } else {
                form.authMode = 2
                keyField.text = ""
            }
        } else {
            const kind = info.authKind !== undefined ? String(info.authKind) : "anahtar"
            form.authMode = kind === "ajan" ? 1 : (kind === "parola" ? 2 : 0)
            if (form.authMode === 0)
                keyField.text = info.identityFile !== undefined ? String(info.identityFile) : ""
            else if (form.authMode === 1)
                keyField.text = info.identityAgent !== undefined ? String(info.identityAgent) : ""
            else
                keyField.text = ""
        }

        form.fieldIndex = 0
    }

    function close() {
        if (!form.opened)
            return
        form.opened = false
        form.closed()
    }

    function back() {
        if (!form.opened)
            return false
        if (picker.opened) {
            picker.close()
            return true
        }
        form.close()
        return true
    }

    // Selects a field; a text field gets input focus directly.
    function focusField(index) {
        form.fieldIndex = index
        const field = form.fieldAt(index)
        if (field) {
            field.input.forceActiveFocus()
            return
        }
        form.forceActiveFocus()
    }

    function moveField(delta) {
        const count = 13
        const base = form.currentIndex()
        form.focusField(((base + delta) % count + count) % count)
    }

    // Enter: the picker in combined fields, the next field in text fields.
    function acceptField() {
        const index = form.currentIndex()
        if (form.fieldHasPicker(index)) {
            form.openPicker(index)
            return
        }
        form.moveField(1)
    }

    function openPicker(index) {
        if (!form.fieldHasPicker(index))
            return

        var items = []
        var i

        if (index === 1) {
            const groups = form.servers ? form.servers.groups : []
            for (i = 1; groups && i < groups.length; ++i)
                items.push({ "label": String(groups[i].name), "value": String(groups[i].name), "action": "pick" })
            items.push({ "label": qsTr("grupsuz"), "value": "", "action": "pick" })
        } else if (index === 6) {
            const keys = form.servers ? form.servers.keyFiles() : []
            for (i = 0; keys && i < keys.length; ++i)
                items.push({ "label": String(keys[i]), "value": String(keys[i]), "action": "pick" })
        } else {
            items.push({ "label": qsTr("yok"), "value": "", "action": "pick" })
            const hosts = form.servers ? form.servers.jumpHosts(form.editAlias) : []
            for (i = 0; hosts && i < hosts.length; ++i)
                items.push({ "label": String(hosts[i]), "value": String(hosts[i]), "action": "pick" })
        }

        items.push({ "label": qsTr("yaz…"), "action": "type" })

        form.fieldIndex = index
        form.pickerField = index
        form.pickerTitle = index === 1 ? qsTr("Grup")
                          : (index === 6 ? qsTr("Anahtar dosyası") : qsTr("Atlama sunucusu"))
        form.pickerModel = items
        picker.open()
    }

    function applyPick(index) {
        const items = form.pickerModel
        const target = form.pickerField
        picker.close()
        if (!items || index < 0 || index >= items.length) {
            form.focusField(target)
            return
        }
        const item = items[index]
        const field = form.fieldAt(target)
        if (field && String(item.action) !== "type")
            field.text = item.value !== undefined ? String(item.value) : String(item.label)
        form.focusField(target)
    }

    function activateField() {
        const index = form.currentIndex()
        if (index === 10) {
            form.test()
            return
        }
        if (index === 11) {
            form.generateKey()
            return
        }
        if (index === 12) {
            form.save()
            return
        }
        form.acceptField()
    }

    function test() {
        if (form.readOnly)
            return
        if (!form.canTest) {
            form.message(qsTr("Önce kaydedin"), "error")
            return
        }
        form.tools.test(form.editAlias)
    }

    function generateKey() {
        if (form.readOnly)
            return
        const alias = nameField.text.trim()
        if (alias.length === 0) {
            form.message(qsTr("Önce bir ad girin"), "error")
            return
        }
        if (!form.tools)
            return
        const argv = form.tools.keygenCommand(alias)
        if (!argv || argv.length === 0)
            return
        form.terminalRequested(argv.join(" "))
    }

    function save() {
        if (form.readOnly) {
            form.message(qsTr("Bu kayıt salt okunur"), "error")
            return
        }

        const alias = nameField.text.trim()
        if (alias.length === 0) {
            form.message(qsTr("Ad boş olamaz"), "error")
            return
        }

        const port = parseInt(portField.text, 10)
        if (isNaN(port) || port < 1 || port > 65535) {
            form.message(qsTr("Port 1–65535 arasında olmalı"), "error")
            return
        }

        var data = {
            "alias": alias,
            "group": groupField.text.trim(),
            "user": userField.text.trim(),
            "hostName": hostField.text.trim(),
            "port": port,
            "proxyJump": jumpField.text.trim(),
            "remoteCommand": commandField.text.trim(),
            "forwards": forwardField.text.trim(),
            "identityFile": "",
            "identityAgent": ""
        }

        if (form.authMode === 0) {
            data.identityFile = keyField.text.trim()
        } else if (form.authMode === 1) {
            const agent = keyField.text.trim()
            data.identityAgent = agent.length > 0 ? agent : "SSH_AUTH_SOCK"
        }

        if (!form.servers || !form.servers.save(data, form.editAlias)) {
            const reason = form.servers ? String(form.servers.lastError) : ""
            form.message(reason.length > 0 ? reason : qsTr("Kaydedilemedi"), "error")
            return
        }

        form.editAlias = alias
        form.message(qsTr("Kaydedildi"), "ok")
        form.close()
    }

    function handleKey(event) {
        if (!form.opened)
            return

        if (picker.opened) {
            if (event.key === Qt.Key_Escape) {
                form.back()
                event.accepted = true
            }
            return
        }

        switch (event.key) {
        case Qt.Key_Escape:
            form.back()
            event.accepted = true
            break
        case Qt.Key_Tab:
        case Qt.Key_Down:
            form.moveField(1)
            event.accepted = true
            break
        case Qt.Key_Backtab:
        case Qt.Key_Up:
            form.moveField(-1)
            event.accepted = true
            break
        case Qt.Key_Return:
        case Qt.Key_Enter:
            form.activateField()
            event.accepted = true
            break
        case Qt.Key_Left:
            if (form.fieldIndex === 5) {
                form.authMode = (form.authMode + 2) % 3
                event.accepted = true
            }
            break
        case Qt.Key_Right:
            if (form.fieldIndex === 5) {
                form.authMode = (form.authMode + 1) % 3
                event.accepted = true
            }
            break
        }
    }

    onOpenedChanged: {
        if (!opened)
            return
        form.fieldIndex = 0
        Qt.callLater(function() { form.focusField(0) })
    }

    Keys.onPressed: (event) => form.handleKey(event)

    Rectangle {
        anchors.fill: parent
        color: Theme.bg

        KAppHeader {
            id: formHeader
            anchors { left: parent.left; right: parent.right; top: parent.top }
            kind: "ssh"
            icon: "server"
            title: form.editAlias.length > 0 ? qsTr("Sunucu düzenle") : qsTr("Yeni sunucu")

            trailing: Text {
                text: form.breadcrumb()
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 12 }
            }
        }

        ColumnLayout {
            id: fieldsColumn
            anchors {
                left: parent.left
                right: parent.right
                top: formHeader.bottom
                bottom: actionRow.top
                leftMargin: 14
                rightMargin: 14
                topMargin: 10
                bottomMargin: 10
            }
            spacing: 8

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 8

                FormField {
                    id: nameField
                    Layout.fillWidth: true
                    label: qsTr("Ad")
                    readOnly: form.readOnly
                    focused: form.fieldIndex === 0
                    onAccepted: form.acceptField()
                }
                FormField {
                    id: groupField
                    Layout.fillWidth: true
                    label: qsTr("Grup")
                    placeholder: qsTr("grupsuz")
                    readOnly: form.readOnly
                    hasPicker: !form.readOnly
                    focused: form.fieldIndex === 1
                    onAccepted: form.acceptField()
                    onPickerRequested: form.openPicker(1)
                }
                FormField {
                    id: userField
                    Layout.fillWidth: true
                    label: qsTr("Kullanıcı")
                    readOnly: form.readOnly
                    focused: form.fieldIndex === 2
                    onAccepted: form.acceptField()
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    FormField {
                        id: hostField
                        Layout.fillWidth: true
                        label: qsTr("Sunucu")
                        readOnly: form.readOnly
                        focused: form.fieldIndex === 3
                        onAccepted: form.acceptField()
                    }
                    FormField {
                        id: portField
                        Layout.preferredWidth: 70
                        label: qsTr("Port")
                        readOnly: form.readOnly
                        focused: form.fieldIndex === 4
                        onAccepted: form.acceptField()
                    }
                }
            }

            Item {
                id: authField
                Layout.fillWidth: true
                Layout.preferredHeight: 52

                Text {
                    anchors { left: parent.left; top: parent.top }
                    text: qsTr("Kimlik doğrulama")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }

                Rectangle {
                    anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: 18 }
                    height: Theme.fieldHeight
                    radius: 7
                    clip: true
                    color: Theme.panel
                    border.width: form.fieldIndex === 5 ? 2 : 1
                    border.color: form.fieldIndex === 5 ? Theme.appColor("ssh") : Theme.border

                    Row {
                        anchors.fill: parent

                        Repeater {
                            model: [qsTr("Anahtar"), qsTr("Ajan (ssh-agent)"), qsTr("Her seferinde parola")]

                            delegate: Rectangle {
                                required property int index
                                required property string modelData

                                width: authField.width / 3
                                height: parent.height
                                color: form.authMode === index ? Theme.appColor("ssh") : "transparent"

                                Text {
                                    anchors.centerIn: parent
                                    text: modelData
                                    color: form.authMode === index ? "#06121F" : Theme.textSoft
                                    font { family: Theme.mono; pixelSize: 12; bold: form.authMode === index }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        form.authMode = index
                                        form.focusField(5)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 8

                FormField {
                    id: keyField
                    Layout.fillWidth: true
                    label: form.authMode === 1 ? qsTr("Ajan soketi") : qsTr("Anahtar dosyası")
                    placeholder: form.authMode === 1 ? "$SSH_AUTH_SOCK" : "~/.ssh/id_ed25519"
                    readOnly: form.readOnly
                    hasPicker: !form.readOnly && form.authMode !== 2
                    focused: form.fieldIndex === 6
                    onAccepted: form.acceptField()
                    onPickerRequested: form.openPicker(6)
                }
                FormField {
                    id: jumpField
                    Layout.fillWidth: true
                    label: qsTr("Atlama sunucusu")
                    placeholder: qsTr("yok")
                    readOnly: form.readOnly
                    hasPicker: !form.readOnly
                    focused: form.fieldIndex === 7
                    onAccepted: form.acceptField()
                    onPickerRequested: form.openPicker(7)
                }
                FormField {
                    id: commandField
                    Layout.fillWidth: true
                    label: qsTr("Açılış komutu")
                    readOnly: form.readOnly
                    focused: form.fieldIndex === 8
                    onAccepted: form.acceptField()
                }
                FormField {
                    id: forwardField
                    Layout.fillWidth: true
                    label: qsTr("Yönlendirme")
                    placeholder: qsTr("8080 localhost:80")
                    readOnly: form.readOnly
                    focused: form.fieldIndex === 9
                    onAccepted: form.acceptField()
                }
            }
        }

        RowLayout {
            id: actionRow
            anchors {
                left: parent.left
                right: parent.right
                bottom: parent.bottom
                leftMargin: 14
                rightMargin: 14
                bottomMargin: 10
            }
            height: 40
            spacing: 8

            Rectangle {
                id: testButton
                Layout.preferredWidth: testLabel.implicitWidth + 28
                Layout.preferredHeight: 40
                radius: 8
                color: Theme.panel
                opacity: form.canTest ? 1 : 0.45
                border.width: form.fieldIndex === 10 ? 2 : 1
                border.color: form.fieldIndex === 10 ? Theme.appColor("ssh") : Theme.border

                Text {
                    id: testLabel
                    anchors.centerIn: parent
                    text: qsTr("Bağlantıyı dene")
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        form.focusField(10)
                        form.test()
                    }
                }
            }

            Rectangle {
                id: keygenButton
                Layout.preferredWidth: keygenLabel.implicitWidth + 28
                Layout.preferredHeight: 40
                radius: 8
                color: Theme.panel
                visible: !form.readOnly
                border.width: form.fieldIndex === 11 ? 2 : 1
                border.color: form.fieldIndex === 11 ? Theme.appColor("ssh") : Theme.border

                Text {
                    id: keygenLabel
                    anchors.centerIn: parent
                    text: qsTr("Yeni anahtar üret")
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        form.focusField(11)
                        form.generateKey()
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                text: form.readOnly ? qsTr("salt okunur") : qsTr("~/.ssh/config ile eşitlenir")
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }

            Rectangle {
                id: saveButton
                Layout.preferredWidth: saveLabel.implicitWidth + 36
                Layout.preferredHeight: 40
                radius: 8
                visible: !form.readOnly
                color: Theme.appColor("ssh")
                border.width: form.fieldIndex === 12 ? 2 : 0
                border.color: Theme.text

                Text {
                    id: saveLabel
                    anchors.centerIn: parent
                    text: qsTr("Kaydet")
                    color: "#06121F"
                    font { family: Theme.mono; pixelSize: 13; bold: true }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        form.focusField(12)
                        form.save()
                    }
                }
            }
        }
    }

    KActionSheet {
        id: picker
        z: 20
        anchors.fill: parent
        kind: "ssh"
        title: form.pickerTitle
        model: form.pickerModel
        onTriggered: (index) => form.applyPick(index)
        onClosed: {
            if (form.opened && form.pickerField >= 0)
                form.focusField(form.pickerField)
        }
    }
}
