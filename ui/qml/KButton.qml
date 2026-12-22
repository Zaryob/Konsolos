import QtQuick
import Konsolos.Common

// A button with its key chip ("A Tamam"). primary uses the app's accent.
Rectangle {
    id: root
    property string text: ""
    property string key: ""
    property bool primary: false
    property color accent: Theme.accent
    signal clicked()

    implicitWidth: row.implicitWidth + 22
    implicitHeight: 34
    radius: 7
    color: primary ? accent : Theme.keycap
    opacity: enabled ? 1 : 0.45
    Accessible.role: Accessible.Button
    Accessible.name: text

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 8
        KKeyChip { visible: root.key.length > 0; key: root.key; anchors.verticalCenter: parent.verticalCenter }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.primary ? Theme.bg : Theme.text
            font { family: Theme.mono; pixelSize: 13; weight: Font.Bold }
        }
    }
    TapHandler { enabled: root.enabled; onTapped: root.clicked() }
}
