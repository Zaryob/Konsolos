import QtQuick
import Konsolos.Common
import Konsolos.Media

// The media app ("Kadran" in the UI): music through MPD with a
// vacuum-fluorescent look. Two sections, switched with L/R: player and library.
FocusScope {
    id: root

    property bool active: false
    property int section: 0

    readonly property var tabs: [
        { "title": qsTr("Çalar") },
        { "title": qsTr("Kitaplık") },
        { "title": qsTr("Video") }
    ]

    property string videoSource: ""

    function openVideo(path) {
        if (musicPlayer.state === "play")
            musicPlayer.togglePause()
        root.videoSource = path
        videoLoader.active = true
    }

    readonly property var hints: root.section === 2 ? [
        { "key": "▲▼", "label": qsTr("Seç") },
        { "key": "A", "label": qsTr("Oynat") },
        { "key": "L/R", "label": qsTr("Bölüm") },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ] : outputPicker.visible ? [
        { "key": "▲▼", "label": qsTr("Seç") },
        { "key": "A", "label": qsTr("Onayla") },
        { "key": "B", "label": qsTr("Kapat") },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ] : root.section === 0 ? [
        { "key": "◀▶", "label": qsTr("Parça") },
        { "key": "A", "label": musicPlayer.state === "play" ? qsTr("Duraklat") : qsTr("Çal") },
        { "key": "▲▼", "label": qsTr("Ses") },
        { "key": "Y", "label": qsTr("Çıkış") },
        { "key": "L/R", "label": qsTr("Kitaplık") },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ] : [
        { "key": "▲▼", "label": qsTr("Seç") },
        { "key": "A", "label": qsTr("Çal") },
        { "key": "X", "label": qsTr("Sıraya ekle") },
        { "key": "L/R", "label": qsTr("Bölüm") },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ]

    readonly property string statusText: musicPlayer.state === "play" ? qsTr("çalıyor")
                                       : musicPlayer.state === "pause" ? qsTr("duraklatıldı")
                                       : qsTr("%n albüm", "", musicPlayer.albums.length)

    function setSection(i) {
        outputPicker.visible = false
        root.section = (i + tabs.length) % tabs.length
        root.restoreFocus()
    }
    // While a video plays, L/R move between its chapters.
    function prevSection() {
        if (videoLoader.active && videoLoader.item) videoLoader.item.chapterStep(-1)
        else setSection(section - 1)
    }
    function nextSection() {
        if (videoLoader.active && videoLoader.item) videoLoader.item.chapterStep(1)
        else setSection(section + 1)
    }
    function openMenu() {
        // START: playback options.
        musicPlayer.toggleRepeat()
    }
    function back() {
        if (videoLoader.active) {
            videoLoader.item.close()
            return true
        }
        if (outputPicker.visible) {
            outputPicker.visible = false
            root.restoreFocus()
            return true
        }
        return false
    }
    function restoreFocus() {
        if (videoLoader.active && videoLoader.item) videoLoader.item.forceActiveFocus()
        else if (outputPicker.visible) outputPicker.forceActiveFocus()
        else if (root.section === 0) playerPage.forceActiveFocus()
        else if (root.section === 1) libraryPage.forceActiveFocus()
        else videoPage.forceActiveFocus()
    }

    onActiveChanged: if (active) restoreFocus()
    onActiveFocusChanged: if (activeFocus) restoreFocus()

    MusicPlayer {
        id: musicPlayer
        Component.onCompleted: {
            musicPlayer.ensureService()
            musicPlayer.connectToServer()
        }
    }

    Binding { target: MediaStatus; property: "musicPlaying"; value: musicPlayer.state === "play" }

    // The headset went away: the shell stops everything and asks before the speaker is used.
    Connections {
        target: MediaStatus
        property bool stoppedMusic: false
        property bool stoppedVideo: false
        function onPauseRequested() {
            stoppedMusic = musicPlayer.state === "play"
            stoppedVideo = MediaStatus.videoPlaying && videoLoader.active
            if (stoppedMusic) musicPlayer.togglePause()
            if (stoppedVideo) videoLoader.item.togglePause()
        }
        function onResumeRequested() {
            if (stoppedMusic && musicPlayer.state === "pause") musicPlayer.togglePause()
            if (stoppedVideo && videoLoader.active && !MediaStatus.videoPlaying) videoLoader.item.togglePause()
            stoppedMusic = false
            stoppedVideo = false
        }
    }

    AudioOutputs {
        id: sound
        active: root.active
    }

    Spectrum {
        id: spectrumAnalyzer
        source: musicPlayer.spectrumSource
        // Only while it is on screen and actually playing.
        active: root.active && root.section === 0 && musicPlayer.state === "play"
    }

    Rectangle { anchors.fill: parent; color: Vfd.glass }

    // Header
    Item {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 30
        Row {
            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
            spacing: 10
            Text {
                text: qsTr("KADRAN")
                color: Vfd.lit
                font { family: Vfd.mono; pixelSize: 13; weight: Font.Bold; letterSpacing: 4 }
            }
            Repeater {
                model: root.tabs
                delegate: Text {
                    required property var modelData
                    required property int index
                    text: "· " + modelData.title.toLocaleUpperCase(Qt.locale("tr_TR"))
                    color: index === root.section ? Vfd.lit : Vfd.dim
                    font { family: Vfd.mono; pixelSize: 12; letterSpacing: 2 }
                    TapHandler { onTapped: root.setSection(parent.index) }
                }
            }
        }
        Row {
            anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            spacing: 6
            KIcon {
                visible: sound.current.bluetooth === true
                anchors.verticalCenter: parent.verticalCenter
                name: "audio"; size: 14; color: Vfd.lit
            }
            Text {
                visible: sound.current.bluetooth === true
                rightPadding: 8
                width: Math.min(implicitWidth, 170)
                elide: Text.ElideRight
                text: (sound.current.label || "").toLocaleUpperCase(Qt.locale())
                      + (MediaStatus.headsetBattery >= 0 ? " " + qsTr("%%1").arg(MediaStatus.headsetBattery) : "")
                color: Vfd.lit
                font { family: Vfd.mono; pixelSize: 11; weight: Font.Bold }
            }
            Rectangle {
                width: 7; height: 7; radius: 4
                anchors.verticalCenter: parent.verticalCenter
                color: musicPlayer.connected ? Vfd.lit : Theme.danger
            }
            Text {
                text: "mpd"
                color: Vfd.dim
                font { family: Vfd.mono; pixelSize: 11 }
            }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Vfd.line }
    }

    PlayerPage {
        id: playerPage
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        visible: root.section === 0
        player: musicPlayer
        spectrum: spectrumAnalyzer
        focus: root.section === 0
        sound: sound
        onOutputRequested: {
            outputPicker.open()
            outputPicker.forceActiveFocus()
        }
    }

    OutputPicker {
        id: outputPicker
        anchors { right: parent.right; bottom: hintBar.top; margins: 10 }
        z: 5
        visible: false
        sound: sound
        onDone: { visible = false; root.restoreFocus() }
    }

    LibraryPage {
        id: libraryPage
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        visible: root.section === 1
        player: musicPlayer
        focus: root.section === 1
    }

    VideoListPage {
        id: videoPage
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        visible: root.section === 2
        focus: root.section === 2
        onOpenVideo: (path) => root.openVideo(path)
    }

    Text {
        anchors { right: parent.right; bottom: hintBar.top; margins: 8 }
        visible: musicPlayer.lastError.length > 0
        text: musicPlayer.lastError
        color: Theme.danger
        font { family: Vfd.mono; pixelSize: 11 }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
        exits: true
    }

    // The player covers the whole app while a video plays.
    Loader {
        id: videoLoader
        anchors.fill: parent
        z: 20
        active: false
        sourceComponent: VideoPlayer {
            source: root.videoSource
            onClosed: {
                videoLoader.active = false
                root.restoreFocus()
            }
        }
        onLoaded: item.forceActiveFocus()
    }
}
