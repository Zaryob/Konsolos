import QtQuick
import Konsolos.Common
import Konsolos.Media

// What Kadran plays, with its transport buttons: in the quick settings and on the lock screen.
Rectangle {
    id: root

    property bool current: false

    // The name was tapped.
    signal opened()

    height: 56
    radius: 10
    color: root.current ? Theme.accentTint : Theme.panel
    border { width: 2; color: root.current ? Theme.accent : Theme.border }

    KIcon {
        id: sign
        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
        name: "music"
        size: 18
        color: Theme.appColor("media")
    }
    Column {
        anchors { left: sign.right; leftMargin: 12; right: transport.left; rightMargin: 12
                  verticalCenter: parent.verticalCenter }
        spacing: 2
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: MediaStatus.songTitle
            textFormat: Text.PlainText
            color: Theme.text
            font { family: Theme.mono; pixelSize: 14; bold: true }
        }
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: [MediaStatus.songArtist, MediaStatus.musicPlaying ? qsTr("çalıyor") : qsTr("duraklatıldı")]
                      .filter((s) => s.length > 0).join(" · ")
            textFormat: Text.PlainText
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }
    MouseArea { anchors.fill: parent; onClicked: root.opened() }
    Row {
        id: transport
        anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
        spacing: 2
        Repeater {
            model: ["prev", MediaStatus.musicPlaying ? "pause" : "play", "next"]
            Item {
                id: transportButton
                required property string modelData
                required property int index
                visible: index === 1 || MediaStatus.canSkip
                width: 40
                height: 40
                MediaGlyph {
                    anchors.centerIn: parent
                    name: transportButton.modelData
                    size: transportButton.index === 1 ? 18 : 14
                    color: transportButton.index === 1 ? Theme.accent : Theme.textSoft
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: transportButton.index === 0 ? MediaStatus.previous()
                             : transportButton.index === 1 ? MediaStatus.togglePause() : MediaStatus.next()
                }
            }
        }
    }
}
