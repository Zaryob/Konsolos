import QtQuick
import Konsolos.Common

// Labelled single-line field with error slot and optional password reveal.
Item {
    id: root

    property string kind: "ssh"
    property string label
    property alias text: input.text
    property alias input: input
    property string placeholder
    property string error
    property bool password: false
    property bool readOnly: false
    property bool revealed: false
    property bool selected: false        // under the arrow-key cursor, not being typed into

    readonly property color appColor: Theme.appColor(root.kind)
    readonly property color appTint: Theme.appTint(root.kind)

    signal accepted()
    signal edited(string text)

    implicitWidth: 200
    implicitHeight: 14 + 4 + Theme.fieldHeight

    Column {
        anchors.fill: parent
        spacing: 4

        Item {
            width: parent.width
            height: 14

            Text {
                anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                text: root.label
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
            Text {
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                visible: text.length > 0
                text: root.error
                color: Theme.danger
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        Rectangle {
            id: box
            width: parent.width
            height: Theme.fieldHeight
            radius: 7
            color: root.error.length > 0 ? Theme.panel
                                               : (input.activeFocus ? root.appTint : Theme.panel)
            border.width: (input.activeFocus || root.selected || root.error.length > 0) ? 2 : 1
            border.color: root.error.length > 0 ? Theme.danger
                                                       : (input.activeFocus || root.selected ? root.appColor : Theme.border)

            MouseArea {
                anchors.fill: parent
                onClicked: input.forceActiveFocus()
            }

            TextInput {
                id: input
                anchors { fill: parent; leftMargin: 10; rightMargin: reveal.visible ? 54 : 10 }
                verticalAlignment: TextInput.AlignVCenter
                color: Theme.text
                selectionColor: root.appColor
                selectedTextColor: Theme.bg
                font { family: Theme.mono; pixelSize: 13 }
                readOnly: root.readOnly
                echoMode: (root.password && !root.revealed) ? TextInput.Password : TextInput.Normal
                passwordCharacter: "•"
                onAccepted: root.accepted()
                onTextEdited: root.edited(text)
                // At either end of the text the field ignores the arrow; it must not move the
                // cursor of the page then.
                Keys.priority: Keys.AfterItem
                Keys.onPressed: (event) => {
                    if (event.key === Qt.Key_Left || event.key === Qt.Key_Right)
                        event.accepted = true
                    // accepted() has been sent and may have moved on to a button; the same Enter
                    // must not press it.
                    else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                        event.accepted = true
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: input.text.length === 0 && root.placeholder.length > 0
                    text: root.placeholder
                    color: Theme.muted
                    font: input.font
                }
            }

            Text {
                id: reveal
                anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                visible: root.password
                text: root.revealed ? qsTr("gizle") : qsTr("göster")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10 }
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -6
                    onClicked: root.revealed = !root.revealed
                }
            }
        }
    }
}
