import QtQuick
import PT35

// Alt çubuktaki tek bir ipucu: tuş başlığı + açıklama.
Row {
    id: root
    property string key
    property string label
    property bool round: key.length === 1
    property color capColor: Theme.keycap
    property color capTextColor: Theme.textSoft

    spacing: 6
    height: 18

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        height: 18
        width: root.round ? 18 : Math.max(18, keyText.implicitWidth + 12)
        radius: root.round ? 9 : (root.key.length > 3 ? 9 : 5)
        color: root.capColor
        Text {
            id: keyText
            anchors.centerIn: parent
            text: root.key
            color: root.capTextColor
            font { family: Theme.mono; pixelSize: root.key.length > 3 ? 10 : 11; bold: true }
        }
    }
    Text {
        anchors.verticalCenter: parent.verticalCenter
        text: root.label
        color: Theme.textSoft
        font { family: Theme.mono; pixelSize: 12 }
    }
}
