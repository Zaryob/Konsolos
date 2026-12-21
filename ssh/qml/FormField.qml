import QtQuick
import Konsolos.Common

// Form alanı: KField + odak çerçevesi ve açılır liste işareti.
Item {
    id: root

    property alias label: field.label
    property alias text: field.text
    property alias input: field.input
    property string placeholder
    property bool readOnly: false
    property bool focused: false
    property bool hasPicker: false

    signal accepted()
    signal pickerRequested()

    implicitWidth: 200
    implicitHeight: Theme.fieldHeight + 18

    KField {
        id: field
        anchors.fill: parent
        kind: "ssh"
        readOnly: root.readOnly
        placeholder: root.placeholder
        onAccepted: root.accepted()
    }

    Text {
        anchors { right: parent.right; top: parent.top; topMargin: 1; rightMargin: 4 }
        visible: root.hasPicker && !root.readOnly
        text: "▾"
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 11 }

        MouseArea {
            anchors.fill: parent
            anchors.margins: -6
            onClicked: root.pickerRequested()
        }
    }

    // Alan seçiliyken çerçeve; giriş odaklıyken KField kendi çerçevesini çizer.
    Rectangle {
        anchors.fill: parent
        anchors.margins: -1
        radius: 9
        color: "transparent"
        border.width: 2
        border.color: Theme.appColor("ssh")
        visible: root.focused && !field.input.activeFocus
    }
}
