import QtQuick
import PT35
import Pt35Retro

// pt35-retro ana penceresi: oyun katmanı ya da (sonraki görevde) kütüphane.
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

    // Kütüphane ekranları: sistemler ve oyun listesi sonraki görevde buraya gelir.
    Item {
        id: library
        anchors.fill: parent
    }

    // Oturum yokken oyun katmanı yok edilir; RetroView ve PauseOverlay Session
    // nesnesinden önce bellekten çıkar (çekirdek dlclose sırası).
    Loader {
        anchors.fill: parent
        active: app.session !== null
        sourceComponent: gameLayer
    }

    Component {
        id: gameLayer

        Item {
            anchors.fill: parent

            RetroView {
                anchors.fill: parent
                session: app.session
                scaleMode: RetroView.Integer
            }

            PauseOverlay {
                anchors.fill: parent
                session: app.session
                visible: app.session !== null && app.session.paused
                title: app.session ? app.session.gameTitle : ""
                info: systemInfo
                slots: app.session ? app.session.saveSlots : []
                stateSupported: app.session ? app.session.stateSupported : true
                playMinutes: app.session ? app.session.playMinutes : 0
                fastForward: app.session ? app.session.fastForward : 1
                onResumeRequested: if (app.session) app.session.resume()
                onFastForwardToggled: if (app.session) app.session.fastForward = app.session.fastForward > 1 ? 1 : 2
                onQuitRequested: if (app.session) app.session.saveAndQuit()
            }
        }
    }
}
