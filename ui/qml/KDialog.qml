import QtQuick
import Konsolos.Common

// A modal question: A accepts, B cancels.
//   KDialog { id: ask; title: "Delete?"; text: "…"; onAccepted: … }  ask.open()
FocusScope {
    id: root
    property string title: ""
    property string text: ""
    property string acceptText: qsTr("Tamam")
    property string cancelText: qsTr("Vazgeç")
    property bool danger: false
    signal accepted()
    signal rejected()

    function open() { visible = true; forceActiveFocus() }
    function close() { visible = false }

    anchors.fill: parent
    visible: false
    z: 100

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_A || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            root.close(); root.accepted()
        } else if (event.key === Qt.Key_B || event.key === Qt.Key_Escape) {
            root.close(); root.rejected()
        }
        event.accepted = true
    }

    Rectangle { anchors.fill: parent; color: Theme.scrim }
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 60, 420)
        height: col.implicitHeight + 32
        radius: 10
        color: Theme.sheetBg
        border.color: Theme.border
        Column {
            id: col
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
            spacing: 10
            Text { text: root.title; color: Theme.text; width: parent.width; wrapMode: Text.Wrap
                   font { family: Theme.mono; pixelSize: 15; weight: Font.Bold } }
            Text { text: root.text; color: Theme.textSoft; width: parent.width; wrapMode: Text.Wrap
                   font { family: Theme.mono; pixelSize: 12 } }
            Row {
                spacing: 8
                KButton { key: "A"; text: root.acceptText; primary: true; accent: root.danger ? Theme.danger : Theme.accent
                          onClicked: { root.close(); root.accepted() } }
                KButton { key: "B"; text: root.cancelText; onClicked: { root.close(); root.rejected() } }
            }
        }
    }
}
