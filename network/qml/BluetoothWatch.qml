import QtQuick
import Konsolos.Network
import Konsolos.Common

// Runs in the shell all the time: tells when a headset is lost and tries to get it back, moves
// the sound to a headset that has just connected, and gives the status bar its icon.
Item {
    id: root

    visible: false

    readonly property var headset: (bluetooth.devices || []).find((d) => d.connected && d.audio) || null
    readonly property int battery: root.headset ? root.headset.battery : -1
    readonly property string barState: !bluetooth.powered ? "" : root.headset ? "sound" : root.lostPath !== "" ? "connecting" : "on"

    // Seconds to wait before each attempt.
    property var retryDelays: [2, 4, 8, 16, 30]
    property int attempt: 0        // 0: not trying
    property string lostPath: ""
    property string lostName: ""

    // Music or a video plays: whether the headset is where the sound goes matters then.
    property bool playing: false

    // A headset went away while in use.
    signal lost(string name)
    signal returned(string name)
    // Any other device went away.
    signal deviceGone(string name)
    signal batteryLow(string name, int percent)

    property var known: null       // paths of the headsets connected so far; null before the first list
    property string newAddress: "" // connected, its output has not appeared yet
    property int looks: 0
    property bool lowWarned: false

    function retry() {
        if (root.attempt >= root.retryDelays.length) {
            root.stopTrying()
            return
        }
        retryTimer.interval = root.retryDelays[root.attempt] * 1000
        ++root.attempt
        retryTimer.restart()
    }
    function stopTrying() {
        retryTimer.stop()
        root.attempt = 0
        root.lostPath = ""
    }

    onBatteryChanged: {
        if (root.battery < 0 || root.battery > 10) {
            root.lowWarned = false
        } else if (root.battery <= 5 && !root.lowWarned) {
            root.lowWarned = true
            root.batteryLow(root.headset.name, root.battery)
        }
    }

    BluetoothState {
        id: bluetooth
        active: true

        onConnectionLost: (path, name, audio) => {
            if (!audio) {
                root.deviceGone(name)
                return
            }
            root.stopTrying()
            root.lostPath = path
            root.lostName = name
            root.retry()
            // The list still is the one from before the loss.
            const address = path.slice(path.indexOf("/dev_") + 5).replace(/_/g, ":")
            const output = root.playing ? sound.outputs.find((o) => o.address === address) : null
            if (output && !output.current)
                root.deviceGone(name)
            else
                root.lost(name)
        }
        onDevicesChanged: {
            const connected = bluetooth.devices.filter((d) => d.connected && d.audio)
            const first = root.known === null
            for (const d of connected) {
                if (d.path === root.lostPath) {
                    root.stopTrying()
                    root.returned(d.name)
                }
                if (!first && !root.known.includes(d.path)) {
                    root.newAddress = d.address
                    root.looks = 0
                    lookTimer.restart()
                    sound.refresh()
                }
            }
            // Forgotten while we were trying.
            if (root.lostPath !== "" && !bluetooth.devices.some((d) => d.path === root.lostPath && d.paired))
                root.stopTrying()
            root.known = connected.map((d) => d.path)
        }
        onChanged: if (!bluetooth.powered) root.stopTrying()
    }

    Timer {
        id: retryTimer
        onTriggered: {
            bluetooth.connectDevice(root.lostPath, true)
            root.retry()
        }
    }

    AudioOutputs {
        id: sound
        active: root.playing && root.headset !== null
        onChanged: {
            if (root.newAddress === "")
                return
            const output = sound.outputs.find((o) => o.address === root.newAddress)
            if (!output)
                return
            root.newAddress = ""
            lookTimer.stop()
            if (!output.current)
                sound.select(output.id)
        }
    }
    // PipeWire makes the output a moment after the connection.
    Timer {
        id: lookTimer
        interval: 500; repeat: true
        onTriggered: {
            if (++root.looks > 20) {
                root.newAddress = ""
                lookTimer.stop()
            } else {
                sound.refresh()
            }
        }
    }
}
