import QtQuick
import Konsolos.Common
import KonsolosRetro

// Text fields and two buttons over a page of the pause menu. ▲ ▼ go from one to the next,
// Enter does so in a field, Esc leaves from anywhere, B from the buttons.
FocusScope {
    id: form

    property string title: ""
    property string note: ""
    property string error: ""
    property bool busy: false
    property string acceptText: qsTr("Kaydet")
    // [{ label, password }]
    property var fields: []
    property int at: 0
    property var session

    readonly property int stops: fields.length + 2

    signal accepted(var values)
    signal canceled()

    function open() {
        error = "";
        busy = false;
        for (let i = 0; i < inputs.count; ++i)
            inputs.itemAt(i).text = "";
        go(0);
    }

    function go(to) {
        at = (to + stops) % stops;
        if (at < fields.length)
            inputs.itemAt(at).take();
        else
            buttons.forceActiveFocus();
    }

    function values() {
        const list = [];
        for (let i = 0; i < inputs.count; ++i)
            list.push(inputs.itemAt(i).text);
        return list;
    }

    function press() {
        if (at < fields.length) {
            go(at + 1);
        } else if (at === fields.length) {
            if (!busy)
                accepted(values());
        } else {
            canceled();
        }
    }

    Keys.onPressed: (event) => {
        const typing = at < fields.length;
        const b = !typing && session ? session.buttonForKey(event.nativeScanCode) : "";
        event.accepted = true;
        if (event.key === Qt.Key_Escape || b === "B")
            canceled();
        else if (event.key === Qt.Key_Up || b === "UP")
            go(at - 1);
        else if (event.key === Qt.Key_Down || event.key === Qt.Key_Tab || b === "DOWN")
            go(at + 1);
        else if (!typing && (event.key === Qt.Key_Left || event.key === Qt.Key_Right))
            go(at === fields.length ? at + 1 : at - 1);
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || b === "A")
            press();
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.retroPanel
        TapHandler {}
    }

    Column {
        anchors {
            top: parent.top
            topMargin: 14
            left: parent.left
            leftMargin: 24
            right: parent.right
            rightMargin: 24
        }
        spacing: 12

        Text {
            text: form.title
            color: Theme.retroText
            font {
                family: Theme.display
                pixelSize: 19
                bold: true
            }
        }
        Text {
            width: parent.width
            visible: text !== ""
            text: form.note
            wrapMode: Text.WordWrap
            color: Theme.retroSoft
            font {
                family: Theme.sans
                pixelSize: 13
            }
        }

        Repeater {
            id: inputs
            model: form.fields

            Column {
                id: field
                required property int index
                required property var modelData
                property alias text: input.text

                function take() { input.forceActiveFocus() }

                width: parent.width
                spacing: 4

                Text {
                    text: field.modelData.label
                    color: Theme.retroQuiet
                    font {
                        family: Theme.sans
                        pixelSize: 12
                    }
                }
                Rectangle {
                    width: parent.width
                    height: 38
                    radius: 8
                    color: Theme.retroBg
                    border.width: input.activeFocus ? 2 : 1
                    border.color: input.activeFocus ? Theme.retroAccent : Theme.retroDim

                    TextInput {
                        id: input
                        objectName: "field" + field.index
                        anchors {
                            fill: parent
                            leftMargin: 10
                            rightMargin: 10
                        }
                        verticalAlignment: TextInput.AlignVCenter
                        clip: true
                        color: Theme.retroText
                        selectionColor: Theme.retroAccent
                        echoMode: field.modelData.password ? TextInput.Password : TextInput.Normal
                        inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                        onActiveFocusChanged: if (activeFocus) form.at = field.index
                        font {
                            family: Theme.sans
                            pixelSize: 15
                        }
                    }
                }
            }
        }

        Row {
            id: buttons
            spacing: 10

            Repeater {
                model: [form.busy ? qsTr("Bekleyin…") : form.acceptText, qsTr("Vazgeç")]

                Rectangle {
                    id: button
                    required property int index
                    required property string modelData
                    readonly property bool current: form.at === form.fields.length + index

                    width: buttonText.implicitWidth + 32
                    height: 36
                    radius: 10
                    color: current ? Theme.retroAccent : Theme.retroChip

                    Text {
                        id: buttonText
                        anchors.centerIn: parent
                        text: button.modelData
                        color: button.current ? Theme.retroAccentText : Theme.retroText
                        font {
                            family: Theme.sans
                            pixelSize: 14
                            bold: button.current
                        }
                    }
                    TapHandler {
                        onTapped: {
                            form.go(form.fields.length + button.index);
                            form.press();
                        }
                    }
                }
            }
        }

        Text {
            objectName: "formError"
            width: parent.width
            visible: text !== ""
            text: form.error
            wrapMode: Text.WordWrap
            color: Theme.danger
            font {
                family: Theme.sans
                pixelSize: 13
            }
        }
    }

    Text {
        anchors {
            left: parent.left
            leftMargin: 24
            bottom: parent.bottom
            bottomMargin: 14
        }
        text: form.at < form.fields.length ? qsTr("Enter sonraki · Esc vazgeç") : qsTr("A seç · B vazgeç")
        color: Theme.retroQuiet
        font {
            family: Theme.sans
            pixelSize: 12
        }
    }
}
