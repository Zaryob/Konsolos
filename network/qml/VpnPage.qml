import QtQuick
import Konsolos.Network
import Konsolos.Common

// VPN: Tailscale status.
FocusScope {
    id: page

    property TailscaleStatus tailscale
    property bool active: false

    function focusPage() {
        page.forceActiveFocus()
    }

    function refresh() {
        if (page.tailscale && !page.tailscale.running)
            page.tailscale.refresh()
    }

    onActiveChanged: {
        if (page.active)
            page.refresh()
    }

    Timer {
        interval: 10000
        repeat: true
        running: page.active && page.tailscale !== null && page.tailscale.available
        onTriggered: page.refresh()
    }

    Column {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Rectangle {
            width: parent.width
            height: 96
            radius: 9
            color: Theme.panel
            border.width: 1
            border.color: Theme.border
            visible: !page.tailscale || !page.tailscale.available

            Text {
                anchors.centerIn: parent
                text: qsTr("tailscale kurulu değil")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 12 }
            }
        }

        Rectangle {
            width: parent.width
            height: 132
            radius: 9
            color: Theme.panel
            border.width: 1
            border.color: Theme.border
            visible: page.tailscale && page.tailscale.available

            Column {
                anchors { fill: parent; margins: 12 }
                spacing: 8

                Row {
                    width: parent.width
                    spacing: 8

                    Text {
                        width: 70
                        text: qsTr("Durum")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                    Text {
                        width: parent.width - 78
                        text: page.tailscale && page.tailscale.stateText.length > 0
                              ? page.tailscale.stateText : qsTr("sorgulanıyor…")
                        color: Theme.text
                        elide: Text.ElideRight
                        font { family: Theme.mono; pixelSize: 12; bold: true }
                    }
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Text {
                        width: 70
                        text: qsTr("IP")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                    Text {
                        width: parent.width - 78
                        text: page.tailscale && page.tailscale.selfIp.length > 0
                              ? page.tailscale.selfIp : "—"
                        color: Theme.text
                        elide: Text.ElideRight
                        font { family: Theme.mono; pixelSize: 12 }
                    }
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Text {
                        width: 70
                        text: qsTr("Eş")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                    Text {
                        width: parent.width - 78
                        text: page.tailscale ? qsTr("%1 cihaz").arg(page.tailscale.peerCount) : "—"
                        color: Theme.text
                        elide: Text.ElideRight
                        font { family: Theme.mono; pixelSize: 12 }
                    }
                }
            }
        }
    }
}
