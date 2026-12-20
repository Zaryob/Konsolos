import QtQuick
import PT35
import Pt35Retro

// pt35-retro ana penceresi: oyun karesi + oyun içi menü.
Window {
    id: root
    width: 640
    height: 480
    visible: true
    visibility: Window.FullScreen
    color: "black"
    title: "pt35-retro"

    SystemInfo {
        id: systemInfo
    }

    RetroView {
        anchors.fill: parent
        session: retroSession
        scaleMode: RetroView.Integer
    }

    PauseOverlay {
        anchors.fill: parent
        visible: retroSession.paused
        title: retroSession.gameTitle
        info: systemInfo
        slots: retroSession.saveSlots
        stateSupported: retroSession.stateSupported
        playMinutes: retroSession.playMinutes
        fastForward: retroSession.fastForward
        onResumeRequested: retroSession.resume()
        onFastForwardToggled: retroSession.fastForward = retroSession.fastForward > 1 ? 1 : 2
        onQuitRequested: retroSession.saveAndQuit()
    }
}
