import QtQuick
import Konsolos.Common

// The state of the running package job: progress bar, password field, or the last lines of
// the log after a failure. Takes no room when there is nothing to show.
FocusScope {
    id: root

    property string kind: "system"

    readonly property bool asking: PackageJob.state === PackageJob.Password
    readonly property bool failed: PackageJob.state === PackageJob.Failed
    readonly property color appColor: Theme.appColor(root.kind)

    implicitHeight: column.implicitHeight
    height: implicitHeight

    function focusPassword() {
        password.input.forceActiveFocus()
    }

    // Returns true if there was a question to cancel.
    function back() {
        if (!root.asking)
            return false
        PackageJob.cancelPassword()
        return true
    }

    onAskingChanged: {
        password.text = ""
        password.revealed = false
    }

    Column {
        id: column
        width: parent.width
        spacing: 6

        Text {
            width: parent.width
            visible: text.length > 0
            text: {
                if (root.asking)
                    return qsTr("Oturum açarken yazdığınız parola")
                if (PackageJob.state === PackageJob.Running)
                    return qsTr("%1 Bu ekrandan çıkabilirsiniz, işlem sürer.").arg(PackageJob.step).trim()
                return root.failed && logText.text.length > 0 ? qsTr("Son satırlar:") : ""
            }
            elide: Text.ElideRight
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }

        Rectangle {
            id: bar
            width: parent.width
            height: 8
            radius: 4
            visible: PackageJob.busy
            color: Theme.bar
            clip: true

            readonly property real value: PackageJob.progress

            Rectangle {
                id: fill
                height: parent.height
                radius: 4
                color: root.appColor
                width: bar.value >= 0 ? parent.width * bar.value : parent.width / 4

                // No percentage yet: a piece that moves back and forth.
                SequentialAnimation on x {
                    running: bar.visible && bar.value < 0
                    loops: Animation.Infinite
                    onStopped: fill.x = 0
                    NumberAnimation { from: 0; to: bar.width * 3 / 4; duration: 900; easing.type: Easing.InOutQuad }
                    NumberAnimation { from: bar.width * 3 / 4; to: 0; duration: 900; easing.type: Easing.InOutQuad }
                }
            }
        }

        KField {
            id: password
            width: parent.width
            visible: root.asking
            kind: root.kind
            label: qsTr("Parola")
            password: true
            error: root.asking ? PackageJob.error : ""
            onAccepted: PackageJob.submitPassword(text)
        }

        Rectangle {
            width: parent.width
            height: logText.implicitHeight + 16
            visible: root.failed && logText.text.length > 0
            radius: 9
            color: Theme.panel
            border.width: 1
            border.color: Theme.border

            Text {
                id: logText
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8 }
                text: PackageJob.log
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 14
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 10 }
            }
        }
    }
}
