import QtQuick
import QtQuick.Controls
import Konsolos.Common
import KonsolosRetro

// Main window of konsolos-retro: library screens and the game layer.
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

    function openEmulators() {
        if (stack.depth > 1)
            stack.pop(null, StackView.Immediate);
        stack.push(emulatorsPage);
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
            onEmulatorsRequested: root.openEmulators()
        }
    }

    Component {
        id: gamesPage

        GamesScreen {
            info: systemInfo
            onBackRequested: stack.pop()
        }
    }

    Component {
        id: emulatorsPage

        EmulatorsScreen {
            info: systemInfo
            onBackRequested: stack.pop()
        }
    }

    // The game layer is destroyed when there is no session; RetroView and PauseOverlay
    // leave memory before the Session object (order of the core's dlclose).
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

        function onDebugOpenEmulators() { root.openEmulators() }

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
                id: view
                anchors.fill: parent
                session: app.session
            }

            PauseOverlay {
                id: menu
                anchors.fill: parent
                session: app.session
                visible: app.session !== null && app.session.paused
                title: app.session ? app.session.gameTitle : ""
                info: systemInfo
                slots: app.session ? app.session.saveSlots : []
                stateSupported: app.session ? app.session.stateSupported : true
                playMinutes: app.session ? app.session.playMinutes : 0
                fastForward: app.session ? app.session.fastForward : 1
                diskCount: app.session ? app.session.diskCount : 0
                diskIndex: app.session ? app.session.diskIndex : 0
                smoothing: view.smoothing
                scaleMode: view.scaleMode
                onResumeRequested: if (app.session) app.session.resume()
                onFastForwardToggled: if (app.session) app.session.fastForward = app.session.fastForward > 1 ? 1 : 2
                onQuitRequested: if (app.session) app.session.saveAndQuit()
                onSmoothingRequested: (value) => view.smoothing = value
                onScaleModeRequested: (mode) => view.scaleMode = mode
                onDiskSelected: (index) => {
                    if (app.session && app.session.selectDisk(index)) {
                        toastText.text = qsTr("Disk %1 takıldı").arg(index + 1);
                        toast.visible = true;
                        toastTimer.restart();
                    }
                }
            }

            Connections {
                target: app.session

                function onSaveFailed(message) {
                    menu.showNotice(message);
                }

                function onScreenshotSaved(path) {
                    menu.showNotice(qsTr("Ekran görüntüsü kaydedildi"));
                }

                function onScreenshotFailed(message) {
                    menu.showNotice(message);
                }
            }

            Rectangle {
                id: toast
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 24
                width: toastText.implicitWidth + 28
                height: toastText.implicitHeight + 14
                radius: 6
                color: Theme.retroPanel
                visible: false

                Text {
                    id: toastText
                    anchors.centerIn: parent
                    color: Theme.retroText
                    font {
                        family: Theme.sans
                        pixelSize: 13
                    }
                }

                Timer {
                    id: toastTimer
                    interval: 2000
                    onTriggered: toast.visible = false
                }
            }
        }
    }
}
