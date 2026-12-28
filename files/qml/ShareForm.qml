import QtQuick
import Konsolos.Common

// Asks for a shared folder of a Windows computer: which one, and who is asking.
FocusScope {
    id: form

    property bool opened: false
    property bool busy: false
    property string error: ""
    property string current: "address"

    signal submitted(string address, string user, string password)
    signal closed()

    readonly property color appColor: Theme.appColor("files")
    readonly property var order: ["address", "user", "password", "add"]
    readonly property bool typing: addressField.input.activeFocus || userField.input.activeFocus
                                   || passwordField.input.activeFocus

    readonly property var hints: form.typing
        ? [ { "key": "Enter", "label": qsTr("Sonraki") }, { "key": "↑ ↓", "label": qsTr("Alan") },
            { "key": "Esc", "label": qsTr("Yazmayı bitir") } ]
        : [ { "key": "↑ ↓", "label": qsTr("Seç") },
            { "key": "A", "label": form.current === "add" ? qsTr("Ekle") : qsTr("Yaz") },
            { "key": "B", "label": qsTr("Kapat") } ]

    visible: form.opened

    function open() {
        addressField.text = ""
        userField.text = ""
        passwordField.text = ""
        form.error = ""
        form.current = "address"
        form.opened = true
        addressField.input.forceActiveFocus()
    }

    function close() {
        if (!form.opened)
            return
        form.opened = false
        // Otherwise the page gives the focus back to this form, which nobody sees any more.
        form.focus = false
        passwordField.text = ""
        form.closed()
    }

    // True if something was closed.
    function back() {
        if (!form.opened)
            return false
        if (form.typing)
            cursor.forceActiveFocus()
        else
            form.close()
        return true
    }

    function field(name) {
        return ({ "address": addressField, "user": userField, "password": passwordField })[name] || null
    }

    function move(delta) {
        const typed = form.typing
        const index = form.order.indexOf(form.current) + delta
        if (index < 0 || index >= form.order.length)
            return
        form.current = form.order[index]
        const next = form.field(form.current)
        if (typed && next)
            next.input.forceActiveFocus()
        else
            cursor.forceActiveFocus()
    }

    function activate() {
        const target = form.field(form.current)
        if (target) {
            target.input.forceActiveFocus()
        } else if (form.opened && !form.busy) {
            form.error = ""
            form.submitted(addressField.text, userField.text, passwordField.text)
        }
    }

    // What was wrong; the form stays as it is.
    function refused(message) {
        form.error = message
        cursor.forceActiveFocus()
    }

    Keys.onPressed: (event) => {
        // Nothing goes on to the list behind: Enter, which a field leaves over, would open the
        // selected row there.
        event.accepted = true
        if (event.key === Qt.Key_Up)
            form.move(-1)
        else if (event.key === Qt.Key_Down)
            form.move(1)
        else if (event.key === Qt.Key_Escape)
            form.back()
        else if (!form.typing && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter))
            form.activate()
    }

    component FormField: KField {
        id: formField
        property string name
        kind: "files"
        width: parent ? parent.width : 0
        readOnly: form.busy
        selected: form.current === formField.name && !formField.input.activeFocus
        onAccepted: form.move(1)
        input.onActiveFocusChanged: if (formField.input.activeFocus) form.current = formField.name
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim
        MouseArea { anchors.fill: parent }
    }

    Item { id: cursor }

    Rectangle {
        anchors.centerIn: parent
        width: 400
        height: content.implicitHeight + 28
        radius: 10
        color: Theme.bg
        border.width: 1
        border.color: Theme.border

        Column {
            id: content
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
            spacing: 9

            Text {
                text: qsTr("Windows paylaşımı ekle")
                color: Theme.text
                font { family: Theme.mono; pixelSize: 14; bold: true }
            }
            FormField {
                id: addressField
                name: "address"
                label: qsTr("Bilgisayar, isterseniz klasörüyle")
                placeholder: "192.168.1.20/Belgeler"
            }
            FormField {
                id: userField
                name: "user"
                label: qsTr("Kullanıcı adı (boşsa konuk)")
            }
            FormField {
                id: passwordField
                name: "password"
                label: qsTr("Parola")
                password: true
            }
            Text {
                width: parent.width
                visible: form.error.length > 0
                text: form.error
                wrapMode: Text.Wrap
                color: Theme.danger
                font { family: Theme.mono; pixelSize: 12 }
            }
            Rectangle {
                readonly property bool selected: form.current === "add"
                width: parent.width
                height: 34
                radius: 7
                color: selected ? form.appColor : "transparent"
                border.width: selected ? 0 : 1
                border.color: Theme.border

                Text {
                    anchors.centerIn: parent
                    text: form.busy ? qsTr("bağlanıyor…") : qsTr("Bağlan ve ekle")
                    color: parent.selected ? Theme.ink : Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12; bold: parent.selected }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: { form.current = "add"; cursor.forceActiveFocus(); form.activate() }
                }
            }
        }
    }
}
