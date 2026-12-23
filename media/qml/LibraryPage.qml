import QtQuick
import Konsolos.Common
import Konsolos.Media

// Album library on the left, play queue on the right.
// Keys: ▲▼ album, A play album, X add to queue.
FocusScope {
    id: root

    required property MusicPlayer player

    readonly property var current: albums.currentIndex >= 0 ? root.player.albums[albums.currentIndex] : null

    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_Up: albums.decrementCurrentIndex(); break
        case Qt.Key_Down: albums.incrementCurrentIndex(); break
        case Qt.Key_A:
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (root.current) root.player.playAlbum(root.current.album, root.current.artist)
            break
        case Qt.Key_X:
            if (root.current) root.player.enqueueAlbum(root.current.album, root.current.artist)
            break
        default:
            return false
        }
        event.accepted = true
        return true
    }

    Keys.onPressed: (event) => root.handleKey(event)

    Rectangle { anchors.fill: parent; color: Vfd.glass }

    Text {
        anchors.centerIn: albums
        visible: albums.count === 0
        width: albums.width - 40
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: root.player.connected ? qsTr("Kitaplık boş. Müzik dosyalarını ~/Music klasörüne kopyala; Kadran onları kendisi bulur.")
                                    : qsTr("mpd'ye bağlanılıyor…")
        color: Vfd.dim
        font { family: Vfd.mono; pixelSize: 12 }
    }

    ListView {
        id: albums
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: 8 }
        width: parent.width * 0.6
        clip: true
        spacing: 4
        model: root.player.albums
        currentIndex: count > 0 ? 0 : -1
        highlightMoveDuration: 120
        delegate: Rectangle {
            id: row
            required property var modelData
            required property int index
            readonly property bool sel: ListView.isCurrentItem
            readonly property bool playingHere: modelData.album === root.player.album
            width: ListView.view.width
            height: 46
            radius: 6
            color: sel ? Qt.rgba(94 / 255, 242 / 255, 214 / 255, 0.08) : "transparent"
            border.color: sel ? Vfd.lit : "transparent"

            Text {
                id: num
                anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                text: String(row.index + 1).padStart(3, "0")
                color: Vfd.amber
                font { family: Vfd.mono; pixelSize: 15; weight: Font.Bold }
            }
            Column {
                anchors { left: num.right; leftMargin: 12; right: badge.left; rightMargin: 8
                          verticalCenter: parent.verticalCenter }
                Text {
                    width: parent.width
                    text: row.modelData.album
                    elide: Text.ElideRight
                    color: row.sel ? Vfd.lit : Vfd.text
                    font { family: Theme.display; pixelSize: 15; weight: Font.Bold }
                }
                Text {
                    width: parent.width
                    text: [row.modelData.artist, row.modelData.date].filter(s => s && s.length > 0).join(" · ")
                    elide: Text.ElideRight
                    color: Vfd.dim
                    font { family: Vfd.mono; pixelSize: 11 }
                }
            }
            Text {
                id: badge
                anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                visible: row.playingHere && root.player.state !== "stop"
                text: qsTr("▶ ÇALIYOR")
                color: Vfd.lit
                font { family: Vfd.mono; pixelSize: 10; weight: Font.Bold }
            }
            TapHandler {
                onTapped: {
                    albums.currentIndex = row.index
                    root.player.playAlbum(row.modelData.album, row.modelData.artist)
                }
            }
        }
    }

    // Queue
    Rectangle {
        anchors { left: albums.right; right: parent.right; top: parent.top; bottom: parent.bottom; margins: 8 }
        radius: 8
        color: Vfd.panel
        border.color: Vfd.line

        Text {
            id: queueTitle
            anchors { left: parent.left; top: parent.top; margins: 12 }
            text: qsTr("SIRA")
            color: Vfd.dim
            font { family: Vfd.mono; pixelSize: 11; letterSpacing: 3 }
        }
        ListView {
            anchors { left: parent.left; right: parent.right; top: queueTitle.bottom; bottom: footer.top
                      leftMargin: 8; rightMargin: 8; topMargin: 8 }
            clip: true
            model: root.player.queue
            currentIndex: root.player.songPos      // keeps the playing song in view
            delegate: Item {
                required property var modelData
                required property int index
                readonly property bool now: index === root.player.songPos
                width: ListView.view.width
                height: 26
                Text {
                    anchors { left: parent.left; leftMargin: 2; verticalCenter: parent.verticalCenter }
                    visible: parent.now
                    text: "▶"
                    color: Vfd.lit
                    font { family: Vfd.mono; pixelSize: 10 }
                }
                Text {
                    anchors { left: parent.left; leftMargin: 18; right: dur.left; rightMargin: 6
                              verticalCenter: parent.verticalCenter }
                    text: parent.modelData.Title || parent.modelData.file
                    elide: Text.ElideRight
                    color: parent.now ? Vfd.lit : Vfd.textSoft
                    font { family: Vfd.mono; pixelSize: 12; weight: parent.now ? Font.Bold : Font.Normal }
                }
                Text {
                    id: dur
                    readonly property int secs: Math.round(Number(parent.modelData.duration || parent.modelData.Time || 0))
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    text: Math.floor(secs / 60) + ":" + String(secs % 60).padStart(2, "0")
                    color: Vfd.dim
                    font { family: Vfd.mono; pixelSize: 11 }
                }
                TapHandler { onTapped: root.player.play(parent.index) }
            }
        }
        Text {
            id: footer
            anchors { left: parent.left; bottom: parent.bottom; margins: 12 }
            text: qsTr("%n parça", "", root.player.queueLength)
            color: Vfd.dim
            font { family: Vfd.mono; pixelSize: 11 }
        }
        Text {
            anchors { right: parent.right; bottom: parent.bottom; margins: 12 }
            readonly property int secs: root.player.queue.reduce(
                (sum, song) => sum + Math.round(Number(song.duration || song.Time || 0)), 0)
            visible: secs > 0
            text: (secs >= 3600 ? Math.floor(secs / 3600) + ":" + String(Math.floor(secs / 60) % 60).padStart(2, "0")
                                : Math.floor(secs / 60)) + ":" + String(secs % 60).padStart(2, "0")
            color: Vfd.dim
            font { family: Vfd.mono; pixelSize: 11 }
        }
    }
}
