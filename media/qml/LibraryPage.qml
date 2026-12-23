import QtQuick
import Konsolos.Common
import Konsolos.Media

// Album library on the left, with the songs that have no album below; play queue on the right.
// Keys: ▲▼ album, A play album, X add to queue.
FocusScope {
    id: root

    required property MusicPlayer player

    // Albums first; what follows them are songs without an album.
    readonly property int albumCount: root.player.albums.length
    readonly property string playingFile: (root.player.queue[root.player.songPos] || {}).file || ""

    property string selectedKey: ""

    function rowKey(entry) {
        return !entry ? "" : entry.file !== undefined ? entry.file : entry.album + "\n" + entry.artist + "\n" + entry.date
    }
    function selectRow(index) {
        if (index < 0 || index >= albums.count)
            return
        albums.currentIndex = index
        root.selectedKey = root.rowKey(albums.model[index])
    }
    function playRow(index) {
        const album = root.player.albums[index]
        if (album)
            root.player.playAlbum(album.album, album.artist)
        else
            root.player.playLooseSong(index - root.albumCount)
    }
    function enqueueRow(index) {
        const album = root.player.albums[index]
        if (album)
            root.player.enqueueAlbum(album.album, album.artist)
        else
            root.player.enqueueLooseSong(index - root.albumCount)
    }

    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_Up: root.selectRow(albums.currentIndex - 1); break
        case Qt.Key_Down: root.selectRow(albums.currentIndex + 1); break
        case Qt.Key_A:
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.playRow(albums.currentIndex)
            break
        case Qt.Key_X:
            root.enqueueRow(albums.currentIndex)
            break
        default:
            return false
        }
        event.accepted = true
        return true
    }

    Keys.onPressed: (event) => root.handleKey(event)

    Text {
        anchors.centerIn: albums
        visible: albums.count === 0
        width: albums.width - 40
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: root.player.connected ? qsTr("Kitaplık boş. Müzik dosyalarını ~/Music klasörüne kopyala; Kadran onları kendisi bulur.")
                                    : qsTr("mpd'ye bağlanılıyor…")
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 12 }
    }

    ListView {
        id: albums
        anchors { left: parent.left; right: queue.left; top: parent.top; bottom: parent.bottom; margins: 8 }
        clip: true
        spacing: 2
        model: root.player.albums.concat(root.player.looseSongs)
        highlightMoveDuration: 120
        // The selection stays on its row when the library changes.
        onModelChanged: {
            const key = root.selectedKey
            const at = model.findIndex((entry) => root.rowKey(entry) === key)
            currentIndex = model.length === 0 ? -1 : Math.max(0, at)
        }
        delegate: Item {
            id: row
            required property var modelData
            required property int index
            readonly property bool loose: modelData.file !== undefined
            // The first album and the first song without an album have a heading above them.
            readonly property bool first: index === 0 || index === root.albumCount
            readonly property bool playingHere: root.player.state !== "stop"
                && (loose ? modelData.file === root.playingFile : modelData.album === root.player.album)
            width: ListView.view.width
            height: entry.height + (first ? 22 : 0)

            Text {
                x: 4; y: 4
                visible: row.first
                text: row.loose ? qsTr("ALBÜMSÜZ ŞARKILAR · %1").arg(root.player.looseSongs.length)
                                : qsTr("ALBÜMLER · %1").arg(root.albumCount)
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
            }
            KListRow {
                id: entry
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                kind: "media"
                rowHeight: 44
                selected: row.ListView.isCurrentItem
                title: row.loose ? row.modelData.Title : row.modelData.album
                subtitle: [row.loose ? row.modelData.Artist : row.modelData.artist, row.modelData.date].filter(s => s && s.length > 0).join(" · ")
                tag: row.playingHere ? qsTr("çalıyor") : ""
                onClicked: {
                    root.selectRow(row.index)
                    root.playRow(row.index)
                }
            }
        }
    }

    // Queue
    Rectangle {
        id: queue
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: 232
        color: Theme.panel

        Rectangle { width: 1; height: parent.height; color: Theme.divider }

        Text {
            id: queueTitle
            anchors { left: parent.left; top: parent.top; leftMargin: 12; topMargin: 12 }
            text: qsTr("SIRA")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }
        ListView {
            anchors { left: parent.left; right: parent.right; top: queueTitle.bottom; bottom: footer.top
                      leftMargin: 12; rightMargin: 12; topMargin: 6; bottomMargin: 6 }
            clip: true
            model: root.player.queue
            currentIndex: root.player.songPos      // keeps the playing song in view
            delegate: Item {
                id: song
                required property var modelData
                required property int index
                readonly property bool now: index === root.player.songPos
                width: ListView.view.width
                height: 24
                Text {
                    anchors { left: parent.left; right: dur.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    text: song.modelData.Title || ""
                    elide: Text.ElideRight
                    color: song.now ? Theme.appColor("media") : Theme.text
                    font { family: Theme.mono; pixelSize: 11; bold: song.now }
                }
                Text {
                    id: dur
                    readonly property int secs: Math.round(Number(song.modelData.duration || song.modelData.Time || 0))
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    text: Math.floor(secs / 60) + ":" + String(secs % 60).padStart(2, "0")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
                TapHandler { onTapped: root.player.play(song.index) }
            }
        }
        Text {
            id: footer
            anchors { left: parent.left; bottom: parent.bottom; leftMargin: 12; bottomMargin: 10 }
            text: qsTr("%n parça", "", root.player.queueLength)
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
        Text {
            anchors { right: parent.right; bottom: parent.bottom; rightMargin: 12; bottomMargin: 10 }
            readonly property int secs: root.player.queue.reduce(
                (sum, song) => sum + Math.round(Number(song.duration || song.Time || 0)), 0)
            visible: secs > 0
            text: (secs >= 3600 ? Math.floor(secs / 3600) + ":" + String(Math.floor(secs / 60) % 60).padStart(2, "0")
                                : Math.floor(secs / 60)) + ":" + String(secs % 60).padStart(2, "0")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }
}
