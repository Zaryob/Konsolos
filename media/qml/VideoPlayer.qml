import QtQuick
import Konsolos.Common
import Konsolos.Media

// Full-area video with a VFD-style on-screen display that hides after a
// few seconds. Keys: ◀▶ 10 s, A pause, ▲▼ volume, X subtitles, Y audio,
// L/R chapter, B back.
FocusScope {
    id: root

    property string source: ""
    signal closed()

    readonly property bool osdVisible: osdTimer.running || video.paused

    function close() {
        video.stop()
        root.closed()
    }

    function poke() { osdTimer.restart() }
    // L/R reach the app as section keys through the shell.
    function chapterStep(delta) {
        root.poke()
        video.chapter(delta)
    }

    function togglePause() { root.poke(); video.togglePause() }

    function handleKey(event) {
        root.poke()
        switch (event.key) {
        case Qt.Key_Left: video.seekRelative(-10); break
        case Qt.Key_Right: video.seekRelative(10); break
        case Qt.Key_Up: video.changeVolume(5); break
        case Qt.Key_Down: video.changeVolume(-5); break
        case Qt.Key_A:
        case Qt.Key_Space:
        case Qt.Key_Return:
        case Qt.Key_Enter:
            video.togglePause(); break
        case Qt.Key_X: video.cycleSubtitle(); break
        case Qt.Key_Y: video.cycleAudio(); break
        case Qt.Key_L: video.chapter(-1); break
        case Qt.Key_R: video.chapter(1); break
        case Qt.Key_B:
        case Qt.Key_Escape:
            root.close(); break
        default:
            return false
        }
        event.accepted = true
        return true
    }

    Keys.onPressed: (event) => root.handleKey(event)
    onSourceChanged: { video.source = root.source; poke() }

    Rectangle { anchors.fill: parent; color: "black" }

    VideoView {
        id: video
        anchors.fill: parent
        onEnded: root.poke()
    }

    Timer { id: osdTimer; interval: 3000 }

    // Top strip
    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 28
        visible: root.osdVisible
        color: Qt.rgba(5 / 255, 9 / 255, 10 / 255, 0.85)
        Row {
            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
            spacing: 10
            Text {
                text: qsTr("KADRAN · VİDEO")
                color: Vfd.lit
                font { family: Vfd.mono; pixelSize: 11; weight: Font.Bold; letterSpacing: 3 }
            }
            Text {
                text: root.source.split("/").pop()
                color: Vfd.text
                elide: Text.ElideMiddle
                width: 260
                font { family: Vfd.mono; pixelSize: 11 }
            }
        }
        Text {
            anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            text: [video.codec, video.codec ? (video.hardware ? qsTr("DONANIM") : qsTr("YAZILIM")) : "", video.resolution]
                    .filter(s => s && s.length > 0).join(" · ")
            color: Vfd.dim
            font { family: Vfd.mono; pixelSize: 11 }
        }
    }

    // Track chips
    Row {
        anchors { right: parent.right; top: parent.top; rightMargin: 12; topMargin: 38 }
        visible: root.osdVisible
        spacing: 6
        Repeater {
            model: [video.subtitleLabel ? qsTr("ALTYAZI %1").arg(video.subtitleLabel) : "",
                    video.audioLabel ? qsTr("SES %1").arg(video.audioLabel) : ""].filter(s => s.length > 0)
            delegate: Rectangle {
                required property string modelData
                height: 22
                width: chipText.implicitWidth + 16
                radius: 4
                color: Qt.rgba(5 / 255, 9 / 255, 10 / 255, 0.85)
                border.color: Vfd.line
                Text {
                    id: chipText
                    anchors.centerIn: parent
                    text: parent.modelData
                    color: Vfd.text
                    font { family: Vfd.mono; pixelSize: 11; weight: Font.Bold }
                }
            }
        }
    }

    // Bottom OSD
    Rectangle {
        id: osd
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 10 }
        height: 96
        radius: 10
        visible: root.osdVisible
        color: Qt.rgba(5 / 255, 9 / 255, 10 / 255, 0.9)
        border.color: Vfd.line

        SegmentClock {
            id: clock
            anchors { left: parent.left; top: parent.top; leftMargin: 14; topMargin: 10 }
            seconds: video.position
            showHours: true
            digitWidth: 16
            digitHeight: 28
        }
        Text {
            anchors { left: clock.right; leftMargin: 10; bottom: clock.bottom }
            readonly property int d: Math.floor(video.duration)
            text: "/ " + String(Math.floor(d / 3600)).padStart(2, "0") + ":"
                  + String(Math.floor(d % 3600 / 60)).padStart(2, "0") + ":" + String(d % 60).padStart(2, "0")
            color: Vfd.dim
            font { family: Vfd.mono; pixelSize: 12 }
        }
        Text {
            anchors { right: parent.right; rightMargin: 14; top: parent.top; topMargin: 14 }
            text: video.error ? video.error : video.chapterTitle
            color: video.error ? Theme.danger : Vfd.text
            elide: Text.ElideRight
            width: Math.min(implicitWidth, osd.width - clock.width - 140)
            font { family: Vfd.mono; pixelSize: 13; weight: Font.Bold }
        }

        // Progress with chapter marks
        Item {
            id: bar
            anchors { left: parent.left; right: parent.right; top: clock.bottom; leftMargin: 14; rightMargin: 14; topMargin: 10 }
            height: 10
            readonly property int cells: 60
            readonly property real fraction: video.duration > 0 ? video.position / video.duration : 0
            Row {
                anchors.fill: parent
                spacing: 2
                Repeater {
                    model: bar.cells
                    delegate: Rectangle {
                        required property int index
                        width: (bar.width - (bar.cells - 1) * 2) / bar.cells
                        height: 8
                        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                        radius: 1
                        color: index < Math.round(bar.fraction * bar.cells) ? Vfd.lit : Vfd.unlit
                    }
                }
            }
            Repeater {
                model: video.chapterTimes
                delegate: Rectangle {
                    required property var modelData
                    visible: video.duration > 0 && modelData > 0
                    x: bar.width * modelData / Math.max(1, video.duration) - 1
                    width: 2
                    height: 12
                    y: -1
                    color: Vfd.amber
                }
            }
        }

        KHintBar {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 4; rightMargin: 4 }
            color: "transparent"
            model: [
                { "key": "◀▶", "label": qsTr("10 sn") },
                { "key": "A", "label": video.paused ? qsTr("Oynat") : qsTr("Duraklat") },
                { "key": "▲▼", "label": qsTr("Ses %1").arg(video.volume) },
                { "key": "X", "label": qsTr("Altyazı") },
                { "key": "L/R", "label": qsTr("Bölüm") },
                { "key": "B", "label": qsTr("Geri"), "trailing": true }
            ]
        }
    }
}
