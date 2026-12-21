import QtQuick
import Konsolos.Common

// Kısa süreli bilgi/hata mesajı.
Rectangle {
    id: root
    property alias text: label.text
    property bool error: false

    function show(msg, isError) {
        text = msg
        error = !!isError
        opacity = 1
        hideTimer.restart()
    }

    width: Math.min(label.implicitWidth + 28, parent ? parent.width - 40 : 600)
    height: 34
    radius: 10
    color: Theme.panel
    border.color: error ? Theme.danger : Theme.border
    border.width: 1
    opacity: 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 150 } }

    Text {
        id: label
        anchors.centerIn: parent
        width: Math.min(implicitWidth, root.width - 28)
        elide: Text.ElideRight
        color: root.error ? Theme.danger : Theme.text
        font { family: Theme.mono; pixelSize: 12 }
    }
    Timer { id: hideTimer; interval: 3500; onTriggered: root.opacity = 0 }
}
