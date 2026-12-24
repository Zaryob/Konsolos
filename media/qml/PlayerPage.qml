import QtQuick
import Konsolos.Common
import Konsolos.Media

// Now playing: title, time, spectrum, progress, transport buttons and volume. Keys: ◀▶ track,
// A play/pause, ▲▼ volume, Y output. The radio has no tracks and no length.
FocusScope {
    id: root

    required property MusicPlayer player
    required property Spectrum spectrum
    required property AudioOutputs sound

    signal outputRequested()

    readonly property bool playing: player.state === "play"
    readonly property bool live: player.kind === "radio"
    readonly property color appColor: Theme.appColor("media")

    function clock(seconds) {
        const s = Math.max(0, Math.floor(seconds))
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
    }

    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_Left: root.player.skip(-1); break
        case Qt.Key_Right: root.player.skip(1); break
        case Qt.Key_Up: root.player.changeVolume(5); break
        case Qt.Key_Down: root.player.changeVolume(-5); break
        case Qt.Key_Y: root.outputRequested(); break
        case Qt.Key_A:
        case Qt.Key_Return:
        case Qt.Key_Enter:
        case Qt.Key_Space:
            root.player.togglePause(); break
        default:
            return false
        }
        event.accepted = true
        return true
    }

    Keys.onPressed: (event) => root.handleKey(event)

    // Message when there is nothing to show yet.
    Text {
        anchors.centerIn: parent
        visible: !root.player.connected || root.player.queueLength === 0
        width: parent.width - 80
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: !root.player.connected
              ? qsTr("mpd'ye bağlanılıyor…")
              : qsTr("Çalma sırası boş. L/R ile kitaplığa geçip bir albüm seç; müzikler ~/Music içinde.")
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 13 }
    }

    Rectangle {
        id: deck
        visible: root.player.connected && root.player.queueLength > 0
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
        height: 248
        radius: 9
        color: Theme.panel
        border.color: Theme.border

        // Track line and modes
        Text {
            id: trackLine
            anchors { left: parent.left; top: parent.top; leftMargin: 14; topMargin: 14 }
            text: [root.live ? qsTr("RADYO") : qsTr("PARÇA %1/%2").arg(root.player.songPos + 1).arg(root.player.queueLength),
                   root.player.fileType, root.player.audioText].filter(s => s && s.length > 0).join(" · ")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
        }
        Row {
            anchors { right: parent.right; rightMargin: 14; verticalCenter: trackLine.verticalCenter }
            spacing: 6
            Repeater {
                model: [
                    { label: qsTr("tekrar"), on: root.player.repeat },
                    { label: qsTr("karışık"), on: root.player.random }
                ]
                delegate: Rectangle {
                    id: mode
                    required property var modelData
                    visible: modelData.on
                    height: 16
                    width: chip.implicitWidth + 12
                    radius: 5
                    color: Theme.chipBg
                    Text {
                        id: chip
                        anchors.centerIn: parent
                        text: mode.modelData.label
                        color: Theme.chipText
                        font { family: Theme.mono; pixelSize: 10 }
                    }
                }
            }
        }

        // Title and artist
        Column {
            anchors { left: parent.left; right: elapsed.left; top: trackLine.bottom; leftMargin: 14; rightMargin: 14; topMargin: 14 }
            spacing: 5
            Text {
                width: parent.width
                text: root.player.title
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Theme.text
                font { family: Theme.mono; pixelSize: 20; bold: true }
            }
            Text {
                width: parent.width
                text: [root.player.artist, root.player.album, root.player.date].filter(s => s && s.length > 0).join(" · ")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 12 }
            }
        }
        Text {
            id: elapsed
            anchors { right: parent.right; top: trackLine.bottom; rightMargin: 14; topMargin: 10 }
            text: root.clock(root.player.elapsed)
            color: root.appColor
            font { family: Theme.mono; pixelSize: 28; bold: true }
        }

        SpectrumBars {
            anchors { left: parent.left; right: parent.right; bottom: progress.top; leftMargin: 14; rightMargin: 14; bottomMargin: 14 }
            height: 96
            levels: root.spectrum.levels
            peaks: root.spectrum.peaks
        }

        Rectangle {
            id: progress
            anchors { left: parent.left; right: total.left; bottom: parent.bottom; leftMargin: 14; rightMargin: 12; bottomMargin: 16 }
            height: 6
            radius: 3
            color: Theme.keycap
            Rectangle {
                width: root.player.duration > 0 ? parent.width * Math.min(1, root.player.elapsed / root.player.duration) : 0
                height: parent.height
                radius: 3
                color: root.appColor
            }
        }
        Text {
            id: total
            anchors { right: parent.right; rightMargin: 14; verticalCenter: progress.verticalCenter }
            text: root.live ? qsTr("canlı") : root.clock(root.player.duration)
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    // Transport and volume
    Row {
        id: transport
        visible: deck.visible
        anchors { left: parent.left; top: deck.bottom; leftMargin: 10; topMargin: 10 }
        spacing: 8
        Repeater {
            model: [
                { glyph: "prev", label: qsTr("Önceki"), act: "prev" },
                { glyph: root.playing ? "pause" : "play", label: root.playing ? qsTr("Duraklat") : qsTr("Çal"), act: "toggle", main: true },
                { glyph: "next", label: qsTr("Sonraki"), act: "next" },
                { glyph: "stop", label: qsTr("Durdur"), act: "stop" }
            ]
            delegate: Rectangle {
                id: button
                visible: !root.live || (modelData.act !== "prev" && modelData.act !== "next")
                required property var modelData
                readonly property color textColor: modelData.main ? Theme.ink : Theme.text
                width: 88
                height: 44
                radius: 7
                color: modelData.main ? root.appColor : Theme.keycap
                Column {
                    anchors.centerIn: parent
                    spacing: 4
                    MediaGlyph {
                        anchors.horizontalCenter: parent.horizontalCenter
                        name: button.modelData.glyph; size: 14; color: button.textColor
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: button.modelData.label
                        color: button.textColor
                        font { family: Theme.mono; pixelSize: 11; bold: button.modelData.main === true }
                    }
                }
                TapHandler {
                    onTapped: {
                        const a = button.modelData.act
                        if (a === "prev") root.player.skip(-1)
                        else if (a === "next") root.player.skip(1)
                        else if (a === "stop") root.player.stop()
                        else root.player.togglePause()
                    }
                }
            }
        }
    }

    Column {
        visible: deck.visible && root.player.volume >= 0
        anchors { left: transport.right; leftMargin: 20; right: parent.right; rightMargin: 14; verticalCenter: transport.verticalCenter }
        spacing: 7
        Item {
            width: parent.width
            height: 14
            Text { text: qsTr("Ses"); color: Theme.textSoft; font { family: Theme.mono; pixelSize: 11 } }
            Text { anchors.right: parent.right; text: qsTr("%%1").arg(root.player.volume); color: Theme.text; font { family: Theme.mono; pixelSize: 11; bold: true } }
        }
        Rectangle {
            width: parent.width
            height: 6
            radius: 3
            color: Theme.keycap
            Rectangle {
                width: parent.width * Math.max(0, Math.min(100, root.player.volume)) / 100
                height: parent.height
                radius: 3
                color: root.appColor
            }
        }
    }

    // Up next
    Text {
        visible: deck.visible
        anchors { left: parent.left; right: output.left; leftMargin: 14; rightMargin: 12; verticalCenter: output.verticalCenter }
        // A station is alone in the queue.
        readonly property var nextSong: root.player.kind === "" ? root.player.queue[root.player.songPos + 1] : undefined
        elide: Text.ElideRight
        text: nextSong ? qsTr("Sıradaki: %1").arg(nextSong.Title) : ""
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 11 }
    }

    // Where the sound goes; opens the list.
    Rectangle {
        id: output
        visible: deck.visible && root.sound.outputs.length > 0
        anchors { right: parent.right; top: transport.bottom; rightMargin: 10; topMargin: 10 }
        width: outputRow.implicitWidth + 20
        height: 24
        radius: 6
        color: "transparent"
        border.color: Theme.border
        Row {
            id: outputRow
            anchors.centerIn: parent
            spacing: 6
            KIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: root.sound.current.bluetooth ? "audio" : "speaker"; size: 13; color: Theme.textSoft
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: root.sound.current.bluetooth ? "Bluetooth" + (root.sound.current.codec ? " · " + root.sound.current.codec : "")
                                                   : qsTr("Hoparlör")
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 11 }
            }
        }
        TapHandler { onTapped: root.outputRequested() }
    }
}
