import QtQuick
import Konsolos.Common
import Konsolos.Media

// The media app ("Kadran" in the UI): music, internet radio and podcasts through MPD, and
// videos. The sections, switched with L/R: player, library, radio, podcasts, video.
FocusScope {
    id: root

    property bool active: false
    property int section: 0

    readonly property var tabs: [
        { "title": qsTr("Çalar") },
        { "title": qsTr("Kitaplık") },
        { "title": qsTr("Radyo") },
        { "title": qsTr("Podcast") },
        { "title": qsTr("Video") }
    ]

    readonly property int videoSection: root.tabs.length - 1

    property string videoSource: ""

    function openVideo(path) {
        if (musicPlayer.state === "play")
            musicPlayer.togglePause()
        root.videoSource = path
        videoLoader.active = true
    }

    readonly property var hints: root.section === root.videoSection ? [
        { "key": "▲▼", "label": qsTr("Seç") },
        { "key": "A", "label": qsTr("Oynat") },
        { "key": "L/R", "label": qsTr("Bölüm") },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ] : outputPicker.visible ? [
        { "key": "▲▼", "label": qsTr("Seç") },
        { "key": "A", "label": qsTr("Onayla") },
        { "key": "B", "label": qsTr("Kapat") },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ] : root.section === 2 || root.section === 3 ? (root.section === 2 ? radioPage : podcastPage).hints.concat([
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ]) : root.section === 0 && musicPlayer.kind === "radio" ? [
        { "key": "A", "label": musicPlayer.state === "play" ? qsTr("Duraklat") : qsTr("Çal") },
        { "key": "▲▼", "label": qsTr("Ses") },
        { "key": "Y", "label": qsTr("Çıkış") },
        { "key": "L/R", "label": qsTr("Bölüm") },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ] : root.section === 0 ? [
        { "key": "◀▶", "label": musicPlayer.kind === "podcast" ? qsTr("30 sn") : qsTr("Parça") },
        { "key": "A", "label": musicPlayer.state === "play" ? qsTr("Duraklat") : qsTr("Çal") },
        { "key": "▲▼", "label": qsTr("Ses") },
        { "key": "Y", "label": qsTr("Çıkış") },
        { "key": "L/R", "label": qsTr("Bölüm") },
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
                                       : musicPlayer.albums.length === 0 && musicPlayer.looseSongs.length > 0
                                         ? qsTr("%n parça", "", musicPlayer.looseSongs.length)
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
        if (root.section === 2)
            return radioPage.back()
        if (root.section === 3)
            return podcastPage.back()
        return false
    }
    function restoreFocus() {
        if (videoLoader.active && videoLoader.item) videoLoader.item.forceActiveFocus()
        else if (outputPicker.visible) outputPicker.forceActiveFocus()
        else if (root.section === 0) playerPage.forceActiveFocus()
        else if (root.section === 1) libraryPage.forceActiveFocus()
        else if (root.section === 2) radioPage.restoreFocus()
        else if (root.section === 3) podcastPage.restoreFocus()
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

    RadioBrowser { id: radioBrowser }
    Podcasts { id: podcasts }

    // An episode goes on where it was left, so its place is written down while it plays.
    function savePodcast() {
        if (musicPlayer.kind === "podcast" && musicPlayer.state !== "stop")
            podcasts.savePosition(musicPlayer.streamId, musicPlayer.elapsed, musicPlayer.duration)
    }
    function playEpisode(key) {
        root.savePodcast()
        if (key === musicPlayer.streamId && musicPlayer.state !== "stop") {
            if (musicPlayer.state === "pause") musicPlayer.togglePause()
        } else {
            musicPlayer.playStream(podcasts.playItem(key))
        }
    }
    Timer {
        interval: 10000
        repeat: true
        running: musicPlayer.kind === "podcast" && musicPlayer.state === "play"
        onTriggered: root.savePodcast()
        // Paused, stopped, or something else plays.
        onRunningChanged: {
            if (running) return
            root.savePodcast()
            podcasts.flush()
        }
    }

    Binding { target: MediaStatus; property: "musicPlaying"; value: musicPlayer.state === "play" }

    Binding { target: MediaStatus; property: "songTitle"; value: musicPlayer.title }
    Binding { target: MediaStatus; property: "songArtist"; value: musicPlayer.artist }
    Binding { target: MediaStatus; property: "canSkip"; value: musicPlayer.kind !== "radio" }
    Binding { target: MediaStatus; property: "hasSong"; value: musicPlayer.title !== "" && musicPlayer.state !== "stop" }
    Connections {
        target: MediaStatus
        function onKeyPressed(direction) {
            const player = videoLoader.active && videoLoader.item ? videoLoader.item : null
            if (direction !== 0) player ? player.chapterStep(direction) : musicPlayer.skip(direction)
            else player ? player.togglePause() : musicPlayer.togglePause()
        }
        function onToggleRequested() { musicPlayer.togglePause() }
        function onNextRequested() { musicPlayer.skip(1) }
        function onPreviousRequested() { musicPlayer.skip(-1) }
    }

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

    Rectangle { anchors.fill: parent; color: Theme.bg }

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "media"
        title: qsTr("Kadran")
        icon: "music"
        tabs: root.tabs
        currentTab: root.section
        onTabClicked: (index) => root.setSection(index)
        trailing: [
            KIcon {
                visible: sound.current.bluetooth === true
                anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                name: "audio"; size: 14; color: Theme.appColor("media")
            },
            Text {
                visible: text.length > 0
                anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                width: Math.min(implicitWidth, 150)
                elide: Text.ElideRight
                text: !musicPlayer.connected ? qsTr("bağlanıyor…")
                    : sound.current.bluetooth !== true ? ""
                    : (sound.current.label || "")
                      + (MediaStatus.headsetBattery >= 0 ? " " + qsTr("%%1").arg(MediaStatus.headsetBattery) : "")
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 11 }
            }
        ]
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

    RadioPage {
        id: radioPage
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        visible: root.section === 2
        player: musicPlayer
        radio: radioBrowser
        focus: root.section === 2
    }

    PodcastPage {
        id: podcastPage
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        visible: root.section === 3
        player: musicPlayer
        podcasts: podcasts
        focus: root.section === 3
        onPlayRequested: (key) => root.playEpisode(key)
    }

    VideoListPage {
        id: videoPage
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        visible: root.section === root.videoSection
        focus: root.section === root.videoSection
        onOpenVideo: (path) => root.openVideo(path)
    }

    Text {
        anchors { right: parent.right; bottom: hintBar.top; margins: 8 }
        width: Math.min(implicitWidth, parent.width - 16)
        elide: Text.ElideRight
        textFormat: Text.PlainText
        visible: text.length > 0
        text: musicPlayer.lastError || (root.section === 2 ? radioBrowser.error : root.section === 3 ? podcasts.error : "")
        color: Theme.danger
        font { family: Theme.mono; pixelSize: 11 }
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
