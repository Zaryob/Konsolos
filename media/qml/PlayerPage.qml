import QtQuick
import QtQuick.Shapes
import Konsolos.Common
import Konsolos.Media

// Now playing: track line, big segment counter, spectrum, progress cells,
// transport buttons and volume. Keys: ◀▶ track, A play/pause, ▲▼ volume, Y output.
FocusScope {
    id: root

    required property MusicPlayer player
    required property Spectrum spectrum
    required property AudioOutputs sound

    signal outputRequested()

    readonly property bool playing: player.state === "play"
    readonly property real remaining: Math.max(0, player.duration - player.elapsed)

    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_Left: root.player.previous(); break
        case Qt.Key_Right: root.player.next(); break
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

    Rectangle { anchors.fill: parent; color: Vfd.glass }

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
        color: Vfd.dim
        font { family: Vfd.mono; pixelSize: 13 }
    }

    Rectangle {
        id: deck
        visible: root.player.connected && root.player.queueLength > 0
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
        height: 236
        radius: 8
        color: Vfd.panel
        border.color: Vfd.line

        // Track line and modes
        Text {
            id: trackLine
            anchors { left: parent.left; top: parent.top; leftMargin: 14; topMargin: 10 }
            text: qsTr("PARÇA %1/%2").arg(String(root.player.songPos + 1).padStart(2, "0"))
                                       .arg(String(root.player.queueLength).padStart(2, "0"))
                  + (root.player.fileType ? "  " + root.player.fileType : "")
                  + (root.player.audioText ? " · " + root.player.audioText : "")
            color: Vfd.dim
            font { family: Vfd.mono; pixelSize: 11; letterSpacing: 1 }
        }
        Row {
            anchors { right: parent.right; top: parent.top; rightMargin: 12; topMargin: 8 }
            spacing: 6
            Repeater {
                model: [
                    { label: qsTr("TEKRAR"), on: root.player.repeat },
                    { label: qsTr("KARIŞIK"), on: root.player.random }
                ]
                delegate: Rectangle {
                    required property var modelData
                    height: 18
                    width: chip.implicitWidth + 12
                    radius: 3
                    color: "transparent"
                    border.color: modelData.on ? Vfd.lit : Vfd.line
                    Text {
                        id: chip
                        anchors.centerIn: parent
                        text: parent.modelData.label
                        color: parent.modelData.on ? Vfd.lit : Vfd.dim
                        font { family: Vfd.mono; pixelSize: 10; weight: Font.Bold; letterSpacing: 1 }
                    }
                }
            }
        }

        // Title and artist
        Column {
            anchors { left: parent.left; top: trackLine.bottom; leftMargin: 14; topMargin: 14
                      right: clock.left; rightMargin: 12 }
            spacing: 6
            Text {
                width: parent.width
                text: root.player.title
                elide: Text.ElideRight
                color: Vfd.lit
                font { family: Theme.display; pixelSize: 24; weight: Font.Bold }
                style: Text.Outline
                styleColor: Qt.rgba(94 / 255, 242 / 255, 214 / 255, 0.18)
            }
            Text {
                width: parent.width
                text: root.player.artist
                      + (root.player.album ? " — " + root.player.album : "")
                      + (root.player.date ? " (" + root.player.date + ")" : "")
                elide: Text.ElideRight
                color: Vfd.litSoft
                font { family: Vfd.mono; pixelSize: 12 }
            }
        }

        // Counter
        SegmentClock {
            id: clock
            anchors { right: parent.right; top: trackLine.bottom; rightMargin: 16; topMargin: 10 }
            seconds: root.player.elapsed
            digitWidth: 30
            digitHeight: 52
        }
        Text {
            anchors { right: clock.right; top: clock.bottom; topMargin: 4 }
            visible: root.player.duration > 0
            text: "−" + Math.floor(root.remaining / 60) + ":" + String(Math.floor(root.remaining % 60)).padStart(2, "0")
            color: Vfd.dim
            font { family: Vfd.mono; pixelSize: 12 }
        }

        SpectrumBars {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 14 }
            height: 96
            levels: root.spectrum.levels
            peaks: root.spectrum.peaks
        }
    }

    // Progress cells
    Row {
        id: progress
        visible: deck.visible
        anchors { left: parent.left; right: parent.right; top: deck.bottom; margins: 10; topMargin: 8 }
        spacing: 2
        readonly property int cells: 60
        readonly property real fraction: root.player.duration > 0 ? root.player.elapsed / root.player.duration : 0
        Repeater {
            model: progress.cells
            delegate: Rectangle {
                required property int index
                width: (progress.width - (progress.cells - 1) * progress.spacing) / progress.cells
                height: 8
                radius: 1
                color: index < Math.round(progress.fraction * progress.cells) ? Vfd.lit : Vfd.unlit
            }
        }
    }

    // Transport and volume
    Row {
        id: transport
        visible: deck.visible
        anchors { left: parent.left; top: progress.bottom; leftMargin: 10; topMargin: 10 }
        spacing: 8
        Repeater {
            model: [
                { glyph: "prev", label: qsTr("ÖNCEKİ"), act: "prev" },
                { glyph: root.playing ? "pause" : "play", label: root.playing ? qsTr("DURAKLAT") : qsTr("ÇAL"), act: "toggle", main: true },
                { glyph: "next", label: qsTr("SONRAKİ"), act: "next" },
                { glyph: "stop", label: qsTr("DURDUR"), act: "stop" }
            ]
            delegate: Rectangle {
                required property var modelData
                width: 66
                height: 52
                radius: 6
                color: Vfd.panel
                border.color: modelData.main ? Vfd.lit : Vfd.line
                Column {
                    anchors.centerIn: parent
                    spacing: 5
                    MediaGlyph { name: parent.parent.modelData.glyph; size: 16; anchors.horizontalCenter: parent.horizontalCenter }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: parent.parent.modelData.label
                        color: Vfd.litSoft
                        font { family: Vfd.mono; pixelSize: 9; letterSpacing: 1 }
                    }
                }
                TapHandler {
                    onTapped: {
                        const a = parent.modelData.act
                        if (a === "prev") root.player.previous()
                        else if (a === "next") root.player.next()
                        else if (a === "stop") root.player.stop()
                        else root.player.togglePause()
                    }
                }
            }
        }
    }

    Item {
        visible: deck.visible && root.player.volume >= 0
        anchors { right: parent.right; rightMargin: 14; verticalCenter: transport.verticalCenter }
        width: 110
        height: 52
        Shape {
            id: dial
            width: 44; height: 44
            anchors.verticalCenter: parent.verticalCenter
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: Vfd.unlit; strokeWidth: 4; fillColor: "transparent"; capStyle: ShapePath.RoundCap
                PathAngleArc { centerX: 22; centerY: 22; radiusX: 18; radiusY: 18; startAngle: 135; sweepAngle: 270 }
            }
            ShapePath {
                strokeColor: Vfd.lit; strokeWidth: 4; fillColor: "transparent"; capStyle: ShapePath.RoundCap
                PathAngleArc { centerX: 22; centerY: 22; radiusX: 18; radiusY: 18; startAngle: 135
                               sweepAngle: 270 * Math.max(0, root.player.volume) / 100 }
            }
        }
        Column {
            anchors { left: dial.right; leftMargin: 10; verticalCenter: parent.verticalCenter }
            Text { text: qsTr("SES"); color: Vfd.dim; font { family: Vfd.mono; pixelSize: 10; letterSpacing: 2 } }
            Text { text: root.player.volume; color: Vfd.lit; font { family: Vfd.mono; pixelSize: 22; weight: Font.Bold } }
        }
    }

    // Up next
    Text {
        visible: deck.visible
        anchors { left: parent.left; top: transport.bottom; leftMargin: 12; topMargin: 10 }
        readonly property var nextSong: root.player.queue[root.player.songPos + 1]
        width: 380
        elide: Text.ElideRight
        text: nextSong ? qsTr("SIRADAKİ  %1").arg(nextSong.Title || nextSong.file) : ""
        color: Vfd.dim
        font { family: Vfd.mono; pixelSize: 11; letterSpacing: 1 }
    }

    // Where the sound goes; opens the list.
    Rectangle {
        visible: deck.visible && root.sound.outputs.length > 0
        anchors { right: parent.right; top: transport.bottom; rightMargin: 10; topMargin: 6 }
        width: outputText.implicitWidth + 16
        height: 20
        radius: 3
        color: "transparent"
        border.color: Vfd.line
        Text {
            id: outputText
            anchors.centerIn: parent
            text: {
                const o = root.sound.current
                return qsTr("ÇIKIŞ  %1").arg(o.bluetooth ? "BT" + (o.codec ? " · " + o.codec : "") : qsTr("HOPARLÖR"))
            }
            color: Vfd.litSoft
            font { family: Vfd.mono; pixelSize: 10; letterSpacing: 1 }
        }
        TapHandler { onTapped: root.outputRequested() }
    }
}
