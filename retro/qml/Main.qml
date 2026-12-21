import QtQuick
import QtQuick.Controls
import Konsolos.Common
import KonsolosRetro

// konsolos-retro ana penceresi: kütüphane ekranları ve oyun katmanı.
Window {
    id: root
    width: 640
    height: 480
    visible: true
    visibility: Window.FullScreen
    color: Theme.retroBg
    title: "konsolos-retro"

    SystemInfo {
        id: systemInfo
    }

    function openGames(systemId) {
        if (!systemId || systemId.length === 0)
            return;
        if (stack.depth > 1)
            stack.pop(null, StackView.Immediate);
        stack.push(gamesPage, { "systemId": systemId });
    }

    StackView {
        id: stack
        objectName: "stack"
        anchors.fill: parent
        initialItem: systemsPage

        pushEnter: Transition {
            NumberAnimation { property: "x"; from: stack.width; to: 0; duration: 110; easing.type: Easing.OutCubic }
        }
        pushExit: Transition {
            NumberAnimation { property: "x"; from: 0; to: -stack.width; duration: 110 }
        }
        popEnter: Transition {
            NumberAnimation { property: "x"; from: -stack.width; to: 0; duration: 110; easing.type: Easing.OutCubic }
        }
        popExit: Transition {
            NumberAnimation { property: "x"; from: 0; to: stack.width; duration: 110 }
        }

        onCurrentItemChanged: if (currentItem) currentItem.forceActiveFocus()
    }

    Component {
        id: systemsPage

        SystemsScreen {
            info: systemInfo
            onSystemActivated: (systemId) => root.openGames(systemId)
        }
    }

    Component {
        id: gamesPage

        GamesScreen {
            info: systemInfo
            onBackRequested: stack.pop()
        }
    }

    // Oturum yokken oyun katmanı yok edilir; RetroView ve PauseOverlay Session
    // nesnesinden önce bellekten çıkar (çekirdek dlclose sırası).
    Loader {
        id: layer
        anchors.fill: parent
        active: app.session !== null
        sourceComponent: gameLayer

        onActiveChanged: if (!active && stack.currentItem) stack.currentItem.forceActiveFocus()
    }

    Connections {
        target: app

        function onDebugOpenGames(systemId) { root.openGames(systemId) }

        function onSessionChanged() {
            if (app.session === null && stack.currentItem)
                stack.currentItem.forceActiveFocus();
        }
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
