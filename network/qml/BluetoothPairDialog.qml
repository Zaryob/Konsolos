import QtQuick
import Konsolos.Common

// Bluetooth pairing confirmation or passkey request; a FocusScope on top of the page.
FocusScope {
    id: root

    property var request: ({})

    readonly property string kind: root.request && root.request.kind !== undefined
                                       ? String(root.request.kind) : ""
    readonly property string deviceName: root.request && root.request.deviceName !== undefined
                                             ? String(root.request.deviceName) : ""
    readonly property string code: root.request && root.request.code !== undefined
                                       ? String(root.request.code) : ""
    readonly property int entered: root.request && root.request.entered !== undefined
                                        ? Number(root.request.entered) : 0

    readonly property bool needsButtons: root.kind === "confirm" || root.kind === "authorize"
    readonly property bool needsInput: root.kind === "pin" || root.kind === "passkey"
    readonly property bool confirmKind: root.kind === "confirm"
    readonly property bool displayKind: root.kind === "display"
    readonly property bool authorizeKind: root.kind === "authorize"

    readonly property color appColor: Theme.appColor("network")

    property int buttonIndex: 1
    property string inputText: ""

    signal accepted(string text)
    signal rejected()

    visible: false

    function reset() {
        root.buttonIndex = 1
        root.inputText = ""
        if (root.needsInput)
            inputField.forceActiveFocus()
        else
            root.forceActiveFocus()
    }

    function acceptAction() {
        if (root.needsInput)
            root.accepted(root.inputText)
        else
            root.accepted("")
    }

    function rejectAction() {
        root.rejected()
    }

    function back() {
        root.rejectAction()
        return true
    }

    onVisibleChanged: {
        if (root.visible)
            root.reset()
        else
            root.focus = false
    }
    onKindChanged: if (root.visible) root.reset()

    Keys.onPressed: (event) => {
        if (!root.visible) {
            event.accepted = false
            return
        }
        if (event.key === Qt.Key_Escape) {
            root.rejectAction()
            event.accepted = true
            return
        }
        if (root.needsButtons) {
            if (event.key === Qt.Key_Left || event.key === Qt.Key_Up) {
                root.buttonIndex = 0
                event.accepted = true
            } else if (event.key === Qt.Key_Right || event.key === Qt.Key_Down) {
                root.buttonIndex = 1
                event.accepted = true
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                if (root.buttonIndex === 0)
                    root.acceptAction()
                else
                    root.rejectAction()
                event.accepted = true
            }
        } else if (root.displayKind) {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                root.rejectAction()
                event.accepted = true
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim

        Rectangle {
            id: panel
            anchors.centerIn: parent
            width: 420
            height: contentColumn.implicitHeight + 32
            radius: 12
            color: Theme.sheetBg
            border.width: 2
            border.color: root.appColor

            Column {
                id: contentColumn
                anchors { fill: parent; margins: 16 }
                spacing: 10

                Text {
                    width: parent.width
                    text: root.deviceName.length > 0 ? root.deviceName : qsTr("Bluetooth cihazı")
                    color: Theme.muted
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11 }
                }

                Text {
                    visible: root.confirmKind || root.displayKind
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.code
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 36; bold: true; letterSpacing: 6 }
                }

                Text {
                    visible: root.confirmKind
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("Bu kod cihazda da görünüyor mu?")
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }

                Text {
                    visible: root.displayKind
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("Bu kodu cihazda yazıp Enter'a basın")
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }

                Text {
                    visible: root.displayKind && root.entered > 0
                    width: parent.width
                    text: qsTr("girilen: %1").arg(root.entered)
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 10 }
                }

                Text {
                    visible: root.authorizeKind
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("%1 cihazına izin verilsin mi?").arg(root.deviceName)
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }

                Rectangle {
                    id: inputBox
                    visible: root.needsInput
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width
                    height: Theme.fieldHeight
                    radius: 7
                    color: Theme.panel
                    border.width: 2
                    border.color: inputField.activeFocus ? root.appColor : Theme.border

                    Text {
                        id: inputLabel
                        anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                        width: 42
                        text: root.kind === "pin" ? qsTr("PIN") : qsTr("Kod")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 10 }
                    }

                    TextInput {
                        id: inputField
                        anchors { fill: parent; leftMargin: inputLabel.width + 20; rightMargin: 10 }
                        verticalAlignment: TextInput.AlignVCenter
                        color: Theme.text
                        selectionColor: root.appColor
                        selectedTextColor: Theme.bg
                        font { family: Theme.mono; pixelSize: 14 }
                        inputMethodHints: root.kind === "passkey" ? Qt.ImhDigitsOnly : Qt.ImhNone
                        maximumLength: root.kind === "passkey" ? 6 : 16
                        text: root.inputText
                        onTextChanged: root.inputText = text
                        Keys.onReturnPressed: (event) => { root.acceptAction(); event.accepted = true }
                        Keys.onEnterPressed: (event) => { root.acceptAction(); event.accepted = true }
                    }
                }

                Row {
                    visible: root.needsButtons
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 10

                    Repeater {
                        model: [
                            { "label": root.authorizeKind ? qsTr("Onayla") : qsTr("Eşleştir"), "accept": true },
                            { "label": qsTr("Vazgeç"), "accept": false }
                        ]

                        delegate: Rectangle {
                            required property var modelData
                            required property int index

                            readonly property bool focused: index === root.buttonIndex

                            width: 120
                            height: 34
                            radius: 8
                            color: modelData.accept ? root.appColor : "transparent"
                            border.width: 2
                            border.color: focused ? Theme.text : Theme.border

                            Text {
                                anchors.centerIn: parent
                                text: modelData.label
                                color: modelData.accept ? "#06121F" : Theme.textSoft
                                font { family: Theme.mono; pixelSize: 12; bold: modelData.accept }
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    root.buttonIndex = index
                                    if (modelData.accept)
                                        root.acceptAction()
                                    else
                                        root.rejectAction()
                                }
                            }
                        }
                    }
                }

                Text {
                    visible: root.needsInput || root.displayKind
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.displayKind ? qsTr("Enter = kapat · Esc = vazgeç")
                                           : qsTr("Enter = eşleştir · Esc = vazgeç")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 10 }
                }
            }
        }
    }
}
