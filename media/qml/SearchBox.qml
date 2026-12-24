import QtQuick
import Konsolos.Common

// The search field above a list. Enter searches, ▼ goes to the list below.
Rectangle {
    id: root

    property alias text: input.text
    property string placeholder
    property bool busy: false
    readonly property bool typing: input.activeFocus

    signal submitted(string words)
    signal leaveRequested()

    function begin() { input.forceActiveFocus() }

    height: 34
    radius: 8
    color: input.activeFocus ? Theme.appTint("media") : Theme.panel
    border.width: input.activeFocus ? 2 : 1
    border.color: input.activeFocus ? Theme.appColor("media") : Theme.border

    MouseArea {
        anchors.fill: parent
        onClicked: input.forceActiveFocus()
    }
    KIcon {
        id: icon
        anchors { left: parent.left; leftMargin: 11; verticalCenter: parent.verticalCenter }
        name: "search"
        size: 14
        color: input.activeFocus ? Theme.appColor("media") : Theme.muted
    }
    TextInput {
        id: input
        anchors { left: icon.right; right: wait.left; top: parent.top; bottom: parent.bottom; leftMargin: 9; rightMargin: 10 }
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        maximumLength: 500
        color: Theme.text
        selectionColor: Theme.appColor("media")
        selectedTextColor: Theme.bg
        font { family: Theme.mono; pixelSize: 13 }
        // At the ends of the text the arrows must not move the cursor of the page.
        Keys.priority: Keys.AfterItem
        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Left || event.key === Qt.Key_Right || event.key === Qt.Key_Up) {
                event.accepted = true
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                root.submitted(input.text)
                event.accepted = true
            } else if (event.key === Qt.Key_Down) {
                root.leaveRequested()
                event.accepted = true
            }
        }

        Text {
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
            visible: input.text.length === 0
            elide: Text.ElideRight
            text: root.placeholder
            color: Theme.muted
            font: input.font
        }
    }
    Text {
        id: wait
        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
        text: root.busy ? qsTr("aranıyor…") : ""
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 11 }
    }
}
