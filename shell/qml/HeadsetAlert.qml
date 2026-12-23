import QtQuick
import Konsolos.Common

// The headset was lost: what was playing has been paused, and A continues on the speaker.
Rectangle {
    id: root

    property string name: ""
    property bool paused: false    // something was playing and has been stopped
    property bool keys: false      // A and B reach the shell; otherwise only touch works
    property int attempt: 0
    property int attempts: 0
    property int secondsLeft: 0
    readonly property bool showing: root.secondsLeft > 0

    signal speakerChosen()

    function open(name, paused, keys) {
        root.name = name
        root.paused = paused
        root.keys = keys
        root.secondsLeft = 8
    }
    function close() { root.secondsLeft = 0 }
    function useSpeaker() {
        root.close()
        if (root.paused)
            root.speakerChosen()
    }

    width: 400
    height: content.implicitHeight + 24
    radius: 10
    visible: root.showing
    color: Qt.tint(Theme.sheetBg, Qt.alpha(Theme.danger, 0.14))
    border { width: 1; color: Theme.danger }

    Timer {
        interval: 1000; repeat: true
        running: root.showing
        onTriggered: --root.secondsLeft
    }

    MouseArea { anchors.fill: parent }

    component Choice: Row {
        id: choice
        property string key
        property string label
        signal chosen()
        spacing: 6
        KKeyChip { anchors.verticalCenter: parent.verticalCenter; visible: root.keys; key: choice.key }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: choice.label
            color: Theme.text
            font { family: Theme.mono; pixelSize: 12; underline: !root.keys }
        }
        TapHandler { margin: 8; onTapped: choice.chosen() }
    }

    Column {
        id: content
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 10

        Item {
            width: parent.width
            height: texts.height
            KIcon {
                id: icon
                anchors.verticalCenter: parent.verticalCenter
                name: "audio-off"; size: 20; color: Theme.danger
            }
            Column {
                id: texts
                anchors { left: icon.right; leftMargin: 12; right: seconds.left; rightMargin: 8 }
                spacing: 3
                Text {
                    width: parent.width
                    text: qsTr("%1 bağlantısı koptu").arg(root.name)
                    color: Theme.text
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 13; bold: true }
                }
                Text {
                    width: parent.width
                    text: root.paused ? qsTr("Çalan duraklatıldı, hoparlöre geçmedi.") : qsTr("Ses artık hoparlörden gelir.")
                    color: Theme.textSoft
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }
            Text {
                id: seconds
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                text: qsTr("%1 sn").arg(root.secondsLeft)
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }
        Item {
            width: parent.width
            height: 20
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.attempt > 0
                text: qsTr("bağlanıyor · %1/%2").arg(root.attempt).arg(root.attempts)
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
            Row {
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                spacing: 14
                Choice { visible: root.paused; key: "A"; label: qsTr("Hoparlörde çal"); onChosen: root.useSpeaker() }
                Choice { key: "B"; label: qsTr("Kapat"); onChosen: root.close() }
            }
        }
    }
}
