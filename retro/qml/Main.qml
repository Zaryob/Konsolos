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

    // The library checks where the sound goes; a game follows what was decided at its start.
    AudioOutputs {
        id: sound
        active: app.session === null
    }
    readonly property bool headset: sound.current.bluetooth === true
    property int headsetId: -1     // where the sound goes back to after the game

    // Starts a game, or first asks about the delay of a Bluetooth headset.
    function start(game, resumeAuto) {
        if (root.headset) {
            const choice = app.library.bluetoothSound(game.relPath);
            if (choice === "") {
                delayDialog.open(game, resumeAuto);
                return true;
            }
            if (choice === "speaker")
                root.useSpeaker();
        }
        return app.play(game, resumeAuto);
    }

    function useSpeaker() {
        const id = sound.current.id;
        if (root.headset && sound.selectSpeaker())
            root.headsetId = id;
    }

    function setBluetoothSound(choice) {
        app.library.setBluetoothSound(app.currentGame.relPath, choice);
        if (choice === "speaker")
            root.useSpeaker();
        else if (root.headsetId >= 0)
            root.restoreHeadset();
    }

    function restoreHeadset() {
        if (root.headsetId >= 0 && sound.outputs.some((o) => o.id === root.headsetId))
            sound.select(root.headsetId);
        root.headsetId = -1;
    }

    // A line at the bottom that goes away by itself.
    function showToast(text) {
        toastText.text = text;
        toast.visible = true;
        toastTimer.restart();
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
            start: root.start
            headset: root.headset
            onSystemActivated: (systemId) => root.openGames(systemId)
            onEmulatorsRequested: root.openEmulators()
        }
    }

    Component {
        id: gamesPage

        GamesScreen {
            info: systemInfo
            start: root.start
            headset: root.headset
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

    SoundDelayDialog {
        id: delayDialog
        anchors.fill: parent
        z: 5
        headsetName: sound.current.label || ""
        delayMs: sound.current.delay || 0
        onDecided: (game, resumeAuto, choice, remember) => {
            stack.currentItem.forceActiveFocus();
            if (choice === "")
                return;
            if (remember)
                app.library.setBluetoothSound(game.relPath, choice);
            if (choice === "speaker")
                root.useSpeaker();
            if (!app.play(game, resumeAuto) && stack.currentItem.showError)
                stack.currentItem.showError();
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

        function onNotice(text) { root.showToast(text) }

        function onSessionChanged() {
            if (app.session === null) {
                root.restoreHeadset();
                if (stack.currentItem)
                    stack.currentItem.forceActiveFocus();
            }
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
                layer.enabled: filter === "crt" && frameSize.width > 0
                layer.smooth: true
                layer.effect: ShaderEffect {
                    readonly property rect picture: view.picture
                    readonly property size pixels: Qt.size(view.width, view.height)
                    readonly property size frame: view.frameSize
                    fragmentShader: "qrc:/KonsolosRetro/shaders/crt.frag.qsb"
                }
            }

            PauseOverlay {
                id: menu
                anchors.fill: parent
                session: app.session
                visible: app.session !== null && app.session.paused
                title: app.session ? app.session.gameTitle : ""
                systemName: app.currentGame.systemName ?? ""
                info: systemInfo
                slots: app.session ? app.session.saveSlots : []
                stateSupported: app.session ? app.session.stateSupported : true
                playMinutes: app.session ? app.session.playMinutes : 0
                fastForward: app.session ? app.session.fastForward : 1
                diskCount: app.session ? app.session.diskCount : 0
                diskIndex: app.session ? app.session.diskIndex : 0
                smoothing: view.smoothing
                scaleMode: view.scaleMode
                filter: view.filter
                activeCheats: app.session ? app.session.activeCheats : 0
                rewindEnabled: app.session ? app.session.rewindEnabled : true
                rewindSupported: app.session ? app.session.rewindSupported : true
                bluetoothSound: visible && app.currentGame.relPath ? app.library.bluetoothSound(app.currentGame.relPath) : ""
                bluetoothRow: !!app.currentGame.relPath && (root.headset || root.headsetId >= 0 || bluetoothSound !== "")
                onBluetoothSoundRequested: (choice) => {
                    root.setBluetoothSound(choice);
                    bluetoothSound = choice;
                }
                onResumeRequested: if (app.session) app.session.resume()
                onFastForwardToggled: if (app.session) app.session.fastForward = app.session.fastForward > 1 ? 1 : 2
                onQuitRequested: if (app.session) app.session.saveAndQuit()
                onSmoothingRequested: (value) => view.smoothing = value
                onScaleModeRequested: (mode) => view.scaleMode = mode
                onFilterRequested: (value) => view.filter = value
                onRewindRequested: (on) => { if (app.session) app.session.rewindEnabled = on }
                onDiskSelected: (index) => {
                    if (app.session && app.session.selectDisk(index))
                        root.showToast(qsTr("Disk %1 takıldı").arg(index + 1));
                }
            }

            AchievementCard {
                id: earned
                anchors {
                    top: parent.top
                    topMargin: 14
                    horizontalCenter: parent.horizontalCenter
                }
                z: 5
            }

            // While SELECT is held with an arrow
            Rectangle {
                objectName: "speedSign"
                visible: app.session !== null && (app.session.rewinding || app.session.fastHeld)
                x: 14
                y: 14
                width: speedText.implicitWidth + 20
                height: 28
                radius: 6
                color: Theme.retroPanel

                Text {
                    id: speedText
                    anchors.centerIn: parent
                    text: app.session && app.session.rewinding ? "\u25c0\u25c0" : "\u25b6\u25b6"
                    color: Theme.retroAccent
                    font {
                        family: Theme.sans
                        pixelSize: 14
                        bold: true
                    }
                }
            }

            Connections {
                target: app.session

                function onAchievementEarned(achievement) { earned.add(achievement) }

                function onRewindRefused() {
                    root.showToast(app.session.rewindSupported ? qsTr("Geri sarma kapalı: Oyun ayarları'ndan açılır")
                                                               : qsTr("Bu oyunda geri sarma yok"));
                }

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
        z: 10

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
