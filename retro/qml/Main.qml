// pt35-retro ana penceresi: oyun karesi + oyun içi menü.
// Renkler ortak PT35 konsol temasından.
import QtQuick
import QtQuick.Window
import PT35
import Pt35Retro

Window {
    id: root
    width: 640
    height: 480
    visible: true
    visibility: Window.FullScreen
    color: "black"
    title: "pt35-retro"

    RetroView {
        id: game
        anchors.fill: parent
        session: retroSession     // main.cpp'deki bağlam özelliği
        scaleMode: RetroView.Integer
    }

    PauseOverlay {
        anchors.fill: parent
        visible: retroSession.paused
        title: retroSession.gameTitle
        onResumeRequested: retroSession.resume()
        onSaveRequested: (slot) => retroSession.saveState(slot)
        onLoadRequested: (slot) => { if (retroSession.loadState(slot)) retroSession.resume() }
        onFastForwardToggled: retroSession.fastForward = retroSession.fastForward > 1 ? 1 : 2
        onQuitRequested: retroSession.saveAndQuit()
        fastForward: retroSession.fastForward
    }
}
