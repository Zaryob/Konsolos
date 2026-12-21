import QtQuick
import Konsolos.Common

// Transient message pill with an optional auto-hide timer.
Rectangle {
    id: root

    property string text
    property string kind: "info"
    property int autoHideMs: 2500

    readonly property color tone: root.kind === "error" ? Theme.danger
                                                            : (root.kind === "ok" ? Theme.ok : Theme.accent)

    function show(message, severity) {
        root.text = message
        root.kind = (severity === undefined || severity === "") ? "info" : severity
        root.visible = true
        if (root.autoHideMs > 0)
            hideTimer.restart()
    }

    function hide() {
        hideTimer.stop()
        root.visible = false
    }

    visible: false
    implicitWidth: label.implicitWidth + 24
    implicitHeight: 28
    radius: 7
    color: Theme.sheetBg
    border.width: 2
    border.color: root.tone

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: Theme.text
        font { family: Theme.mono; pixelSize: 12 }
    }

    Timer {
        id: hideTimer
        interval: root.autoHideMs > 0 ? root.autoHideMs : 1
        repeat: false
        onTriggered: root.visible = false
    }
}
