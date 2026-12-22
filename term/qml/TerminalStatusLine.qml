import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// Status line: mode, folder, git, last command, and the grid size on the right.
Rectangle {
    id: root
    property var session: null
    property int columns: 80
    property int rows: 24

    implicitHeight: 22
    color: Theme.bar

    function formatDuration(ms) {
        if (ms < 1000)
            return qsTr("%1 ms").arg(Math.round(ms))
        if (ms < 60000)
            return qsTr("%1 sn").arg((ms / 1000).toFixed(1))
        if (ms < 3600000)
            return qsTr("%1 dk %2 sn").arg(Math.floor(ms / 60000)).arg(Math.floor((ms % 60000) / 1000))
        return qsTr("%1 sa %2 dk").arg(Math.floor(ms / 3600000)).arg(Math.floor((ms % 3600000) / 60000))
    }

    function gitText() {
        if (!root.session)
            return ""
        var text = "⎇ " + root.session.gitBranch
        if (root.session.gitAhead > 0)
            text += " ↑" + root.session.gitAhead
        if (root.session.gitBehind > 0)
            text += " ↓" + root.session.gitBehind
        return text
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.divider
    }

    Row {
        id: rightGroup
        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
        spacing: 12

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.columns + "×" + root.rows
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 11 }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "UTF-8"
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 11 }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("SELECT geçiş")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    Item {
        id: leftRegion
        anchors { left: parent.left; right: rightGroup.left; top: parent.top; bottom: parent.bottom; rightMargin: 10 }

        Rectangle {
            id: modeChip
            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
            height: 22
            width: modeLabel.implicitWidth + 18
            color: Theme.accent

            Text {
                id: modeLabel
                anchors.centerIn: parent
                text: root.session ? root.session.modeName : ""
                color: Theme.bg
                font { family: Theme.mono; pixelSize: 11; bold: true }
            }
        }

        Row {
            id: tailGroup
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 10

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.session !== null && root.session.gitBranch.length > 0
                text: root.gitText()
                color: Theme.ok
                font { family: Theme.mono; pixelSize: 11 }
            }

            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                visible: root.session !== null && root.session.lastExitCode >= 0

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.session ? qsTr("son: %1").arg(root.session.lastExitCode) : ""
                    color: (root.session && root.session.lastExitCode !== 0) ? Theme.danger : Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.session !== null && root.session.lastDurationMs >= 0
                    text: (root.session && root.session.lastDurationMs >= 0)
                          ? " · " + root.formatDuration(root.session.lastDurationMs) : ""
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }
        }

        Text {
            id: cwdText
            anchors {
                left: modeChip.right; leftMargin: 10
                right: tailGroup.left; rightMargin: 10
                verticalCenter: parent.verticalCenter
            }
            text: root.session ? root.session.displayCwd : ""
            elide: Text.ElideMiddle
            color: Theme.textSoft
            font { family: Theme.mono; pixelSize: 11 }
        }
    }
}
