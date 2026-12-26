import QtQuick
import QtQuick.Window
import QtWayland.Compositor
import QtWayland.Compositor.XdgShell
import Konsolos.Common
import Konsolos.Shell
import Konsolos.Assistant
import Konsolos.Media

// konsolos-shell: Wayland compositor + home screen.
// Keys are handled in InputRouter (src/inputrouter_logic.cpp):
//   SELECT short: switch panel, twice: last app, held: home screen
//   START the menu of the app in front (quick settings on the home screen)
//   Both act when they are released; nothing opens while they are held, so that a key
//   pressed together with them does only its own job
//   A confirm, B back, L/R section; X/Y go to the app
//   Ctrl+Shift+Space panel, Ctrl+Shift+0…8 app, Meta+L lock
// Fallbacks: Alt+Tab last app, Ctrl+Alt+Q close the window in front
WaylandCompositor {
    id: comp
    socketName: "konsolos-0"

    property bool homeVisible: true
    property int currentWindow: -1
    property int currentInProcess: -1
    property bool currentFullscreen: false
    property bool locked: false

    // Turning the screen off: the wish (screenOff), the DPMS state and the timing between them.
    property bool screenOff: false
    property bool displayAsleep: false
    property bool waitingDpmsOff: false
    property int offSwapCount: 0
    property int offRetries: 0
    property bool offRetryPending: false

    // Temporarily turns off the automatic "0 tabs → newTab()" while opening.
    property bool suppressAutoTab: false
    property var launchedBy: ({})    // pid -> apps.json id
    property var x11Titles: ({})     // pid of an X server -> { title, started } of the program in it
    property var windowless: ({})    // pid -> { app, started }, until a window opens
    property var crashedApps: ({})   // apps.json id -> crashed

    // Context properties set in main.cpp; null when the QML is loaded on its own.
    readonly property var router: typeof inputRouter !== "undefined" ? inputRouter : null
    readonly property var host: typeof appHost !== "undefined" ? appHost : null
    readonly property var dp: typeof displayPower !== "undefined" ? displayPower : null
    readonly property bool realDpms: dp !== null && dp.available === true

    // The screen saver: like the screen being off, but something moves on the black layer.
    property bool saverOn: false

    readonly property string appKindName: {
        if (comp.homeVisible)
            return "home"
        // The keys belong to Katip while it covers the window of an app.
        if (comp.currentInProcess >= 0 || comp.assistantOpen)
            return "inProcess"
        return comp.currentAppKey() === "retro" ? "console" : "external"
    }

    Binding {
        target: comp.router
        property: "appKind"
        value: comp.appKindName
        when: comp.router !== null
        restoreMode: Binding.RestoreNone
    }
    Binding {
        target: comp.router
        property: "locked"
        // No key is interpreted while the screen is off either; SELECT and START wake it up.
        value: comp.locked || comp.screenOff
        when: comp.router !== null
        restoreMode: Binding.RestoreNone
    }
    Binding {
        target: comp.router
        property: "questionOpen"
        value: headsetAlert.showing && headsetAlert.paused && headsetAlert.keys
        when: comp.router !== null
        restoreMode: Binding.RestoreNone
    }
    Binding {
        target: comp.router
        property: "panelOpen"
        value: switcher.open
        when: comp.router !== null
        restoreMode: Binding.RestoreNone
    }

    onAppKindNameChanged: comp.restartIdle()
    onScreenOffChanged: {
        // Under the screen saver the time until the screen goes off runs on.
        if (!comp.saverOn) comp.restartIdle()
        comp.resumeShown()
    }

    // The keyboard layout sent to clients must match the shell's, or Wayland clients open
    // with the US layout. Empty values mean Qt's default.
    Component.onCompleted: {
        // Not from a window on another desktop, which has told them its own display.
        if (Qt.application.arguments.indexOf("--window") < 0)
            launcher.publishDisplay()
        comp.restartIdle()
        if (typeof konsolosXkb === "undefined" || !konsolosXkb) return
        const keymap = comp.defaultSeat.keymap
        if (konsolosXkb.layout) keymap.layout = konsolosXkb.layout
        if (konsolosXkb.variant) keymap.variant = konsolosXkb.variant
        if (konsolosXkb.options) keymap.options = konsolosXkb.options
        if (konsolosXkb.model) keymap.model = konsolosXkb.model
    }

    SystemInfo { id: sys }

    // Wi-Fi and Bluetooth for the quick settings; loaded when they are first opened.
    Loader {
        id: quickNetwork
        property bool wanted: false
        readonly property var entry: comp.entryById("network")
        active: wanted && entry !== null && !!entry.qmlUrl
        source: "qrc:/qt/qml/Konsolos/Network/qml/QuickNetwork.qml"
        Binding { target: quickNetwork.item; property: "active"; value: quick.open; when: quickNetwork.item !== null }
        Connections { target: quick; function onOpenChanged() { if (quick.open) quickNetwork.wanted = true } }
    }

    // Bluetooth headsets, always watched: the status bar, lost connections and reconnecting.
    Loader {
        id: bluetoothWatch
        readonly property var entry: comp.entryById("network")
        active: entry !== null && !!entry.qmlUrl
        source: "qrc:/qt/qml/Konsolos/Network/qml/BluetoothWatch.qml"
        Binding { target: bluetoothWatch.item; property: "playing"; value: MediaStatus.musicPlaying || MediaStatus.videoPlaying; when: bluetoothWatch.item !== null }
        Binding { target: MediaStatus; property: "headsetBattery"; value: bluetoothWatch.item ? bluetoothWatch.item.battery : -1 }
        Connections {
            target: bluetoothWatch.item
            function onLost(name) {
                // The key hints are shown only when A and B do reach the shell.
                const keys = (comp.homeVisible || comp.currentInProcessItem() !== null) && !comp.router.textFocus()
                headsetAlert.open(name, MediaStatus.pausePlayback(), keys)
            }
            function onReturned(name) {
                headsetAlert.close()
                Notifier.post(qsTr("%1 yeniden bağlandı").arg(name), "ok", "bluetooth")
            }
            function onDeviceGone(name) { Notifier.post(qsTr("%1 bağlantısı kesildi").arg(name), "info", "bluetooth") }
            function onBatteryLow(name, percent) { Notifier.post(qsTr("%1 pili %%2").arg(name).arg(percent), "error", "battery") }
        }
    }

    ReleaseNotice {
        onReleased: (version) => Notifier.post(qsTr("Konsolos %1 çıktı · Sistem › Güç › Güncelle").arg(version), "info", "update")
    }

    // The offline assistant; stopped while a game runs or the battery is low.
    Assistant {
        id: assistantService
        gameMode: Notifier.gameMode
        videoMode: MediaStatus.videoPlaying
        batteryPercent: sys.batteryPercent
        charging: sys.charging
        cpuTemp: sys.cpuTemp
    }
    Component {
        id: assistantPanelComponent
        AssistantPanel { assistant: assistantService }
    }

    // Battery and temperature warnings; each fires once until the value recovers.
    QtObject {
        id: healthWatch
        property bool lowWarned: false
        property bool criticalWarned: false
        property bool hotWarned: false

        function check() {
            const p = sys.batteryPercent
            if (p < 0 || sys.charging || p > 25) {
                lowWarned = false
                criticalWarned = false
            } else if (p <= 10 && !criticalWarned) {
                criticalWarned = true
                lowWarned = true
                Notifier.post(qsTr("Pil %%1 · şarja takın").arg(p), "error", "battery")
            } else if (p <= 20 && !lowWarned) {
                lowWarned = true
                Notifier.post(qsTr("Pil %%1").arg(p), "warn", "battery")
            }

            const t = sys.cpuTemp
            if (t > 0 && t < 75) {
                hotWarned = false
            } else if (t >= 80 && !hotWarned) {
                hotWarned = true
                Notifier.post(qsTr("İşlemci %1°C · yavaşlayabilir").arg(Math.round(t)), "warn", "temperature")
            }
        }
    }
    Connections {
        target: sys
        function onChanged() { healthWatch.check() }
    }
    Launcher {
        id: launcher
        socketName: comp.socketName
        onLaunchFailed: (title, reason) =>
            Notifier.post(qsTr("%1 açılamadı: %2").arg(qsTranslate("apps", title)).arg(reason), "error")
        onAppExited: (pid, exitCode, crashed) => comp.handleAppExited(pid, exitCode, crashed)
    }

    // Installed apps, reported by the Apps screen.
    property var installedApps: []
    property var storeApps: []       // installed with the store
    readonly property var allApps: launcher.apps.filter((app) => app.id !== "apps").concat(installedApps, storeApps)
    readonly property var homeIds: {
        homeLayout.chosen   // evaluated again when the choice changes
        return homeLayout.resolve(allApps.map((app) => app.id))
    }
    readonly property var homeApps: homeIds.map((id) => allApps.find((app) => app.id === id))
    readonly property var appsEntry: host ? host.appByKey("apps") : null

    HomeLayout { id: homeLayout }

    HomeTopic {
        id: homeTopic
        apps: launcher.apps.concat(comp.installedApps, comp.storeApps)    // the Apps screen as well
        crashed: comp.crashedApps
    }

    // Opens the Apps screen; with a slot, the app picked there goes to that place.
    function openApps(slot, replaced) {
        if (!comp.appsEntry || !(comp.appsEntry.number > 0)) return
        comp.activateApp(comp.appsEntry.number)
        const app = comp.currentInProcessItem()
        if (app && replaced) app.startChoosing(slot, replaced)
    }

    function placeOnHome(slot, app) {
        homeLayout.place(comp.homeIds, slot, app.id)
        comp.showHome()
        home.select(slot)
    }

    function refreshInstalledApps() {
        for (let i = 0; i < inProcessLoaders.count; ++i) {
            const loader = inProcessLoaders.itemAt(i)
            if (loader && loader.item && loader.item.refreshApps) loader.item.refreshApps()
        }
    }

    ListModel { id: windows }   // { toplevel, xdgSurface, appKey, title, fullscreen, pid }

    // Programs from the store do not know that they are out of sight: a game would go on playing
    // its sound. They are stopped while another screen is in front, and go on where they were.
    function suspendHidden() {
        const shown = !comp.homeVisible && !comp.locked && !comp.screenOff && comp.currentWindow >= 0
                      && comp.currentWindow < windows.count ? windows.get(comp.currentWindow).pid : -1
        for (let i = 0; i < windows.count; ++i) {
            const row = windows.get(i)
            if (String(row.appKey).indexOf("store:") !== 0 || row.pid === shown || row.pid === comp.closingPid)
                continue
            launcher.suspend(row.pid)
        }
    }

    function resumeShown() {
        if (!comp.homeVisible && !comp.locked && !comp.screenOff
                && comp.currentWindow >= 0 && comp.currentWindow < windows.count)
            launcher.resume(windows.get(comp.currentWindow).pid)
        suspendTimer.restart()
    }

    // It gets a moment to notice that it is no longer in front.
    Timer {
        id: suspendTimer
        interval: 700
        onTriggered: comp.suspendHidden()
    }

    // Closes the window of an app from the switch panel.
    property int closingPid: -1
    function closeApp(id) {
        for (let i = 0; i < windows.count; ++i) {
            const row = windows.get(i)
            if (row.appKey !== id)
                continue
            comp.closingPid = row.pid
            launcher.resume(row.pid)
            row.toplevel.sendClose()
            closeTimer.appId = id
            closeTimer.restart()
            return
        }
    }

    // Still there: it probably asks something, such as whether to save.
    Timer {
        id: closeTimer
        property string appId
        interval: 4000
        onTriggered: {
            comp.closingPid = -1
            for (let i = 0; i < windows.count; ++i)
                if (windows.get(i).appKey === closeTimer.appId) { comp.showWindow(i); return }
        }
    }

    // The home tile for an id
    function appById(id) {
        const list = comp.allApps
        for (let i = 0; i < list.length; ++i) {
            if (list[i] && list[i].id === id) return list[i]
        }
        return null
    }

    // The apps.json entry for a toplevel: by the id key first, then by the client's appId.
    function appForToplevel(key, appId) {
        const direct = appById(key)
        if (direct) return direct
        if (!appId) return null
        const list = launcher.apps
        for (let i = 0; i < list.length; ++i) {
            if (list[i] && list[i].appId === appId) return list[i]
        }
        return null
    }

    // The row of a toplevel in the windows model, or -1.
    function windowIndexFor(toplevel) {
        for (let i = 0; i < windows.count; ++i) {
            if (windows.get(i).toplevel === toplevel) return i
        }
        return -1
    }

    // Tile id -> number of open windows
    function windowCounts() {
        const counts = {}
        for (let i = 0; i < windows.count; ++i) {
            const id = windows.get(i).appKey
            counts[id] = (counts[id] || 0) + 1
        }
        return counts
    }

    // A new object each time, so that bindings are evaluated again.
    function markCrashed(id) {
        crashedApps = Object.assign({}, crashedApps, { [id]: true })
    }

    function clearCrashed(id) {
        if (!crashedApps[id]) return
        const copy = Object.assign({}, crashedApps)
        delete copy[id]
        crashedApps = copy
    }

    // When a process ends: if it was opened from a tile, record a crash there.
    function handleAppExited(pid, exitCode, crashed) {
        const id = launchedBy[pid]
        if (id === undefined) return
        const start = windowless[pid]
        const x11Title = x11Titles[pid]
        delete launchedBy[pid]
        delete windowless[pid]
        delete x11Titles[pid]
        // It ended with an error at once, without a window: most likely it only knows X11.
        // A program that ran for longer has done something, so it is not started again.
        // 127: there is no such program.
        if (start && exitCode !== 0 && exitCode !== 127 && Date.now() - start.started < 10000) {
            const next = launcher.launchX11(start.app.command, start.app.title)
            if (next > 0) {
                launchedBy[next] = id
                x11Titles[next] = { title: start.app.title, started: Date.now() }
            }
            return
        }
        // The X server ends with the program; this soon, the program did not start there either.
        if (x11Title && Date.now() - x11Title.started < 3000) {
            //: Notification: an app ended right after it was started, %1 = its name
            Notifier.post(qsTr("%1 açılamadı").arg(qsTranslate("apps", x11Title.title || "")), "error")
            return
        }
        if (!crashed) return
        markCrashed(id)
        const known = appById(id)
        const name = known && known.title ? qsTranslate("apps", known.title) : id
        //: Notification: an app closed unexpectedly
        Notifier.post(qsTr("%1 çöktü").arg(name), "error")
    }

    function currentAppKey() {
        if (comp.homeVisible || comp.currentWindow < 0 || comp.currentWindow >= windows.count)
            return ""
        const row = windows.get(comp.currentWindow)
        return row && row.appKey ? row.appKey : ""
    }

    function currentAppId() {
        if (comp.currentInProcess >= 0 && comp.host) {
            const entry = comp.host.app(comp.currentInProcess)
            if (entry && entry.id)
                return entry.id
        }
        const key = comp.currentAppKey()
        if (!key) return "home"
        return comp.host ? comp.host.idForAppKey(key) : key
    }

    function barTitle() {
        if (comp.homeVisible)
            return ""
        if (comp.currentInProcess >= 0 && comp.host) {
            const entry = comp.host.app(comp.currentInProcess)
            return entry && entry.title ? entry.title : ""
        }
        if (comp.currentWindow < 0 || comp.currentWindow >= windows.count)
            return ""
        const row = windows.get(comp.currentWindow)
        return row && row.title ? row.title : ""
    }

    function barKind() {
        if (comp.homeVisible)
            return "home"
        if (comp.currentInProcess >= 0 && comp.host) {
            const entry = comp.host.app(comp.currentInProcess)
            return entry && entry.id ? entry.id : "terminal"
        }
        return comp.currentAppKey() === "retro" ? "console" : "terminal"
    }

    function showHome() {
        homeVisible = true
        currentWindow = -1
        currentInProcess = -1
        currentFullscreen = false
        if (comp.host) comp.host.noteShown("home")
        comp.refreshInstalledApps()
        if (!locked && !comp.screenOff) home.forceActiveFocus()
    }

    function showWindow(index) {
        if (index < 0 || index >= windows.count) { showHome(); return }
        currentWindow = index
        currentInProcess = -1
        homeVisible = false
        currentFullscreen = windows.get(index).fullscreen === true
        if (comp.host) comp.host.noteShown(comp.host.idForAppKey(windows.get(index).appKey))
        if (!locked && !comp.screenOff) focusTimer.restart()
    }

    function showInProcess(entry) {
        if (!entry || entry.number <= 0) { showHome(); return }
        currentInProcess = entry.number
        currentWindow = -1
        currentFullscreen = false
        homeVisible = false
        if (comp.host) comp.host.noteShown(entry.id)
        if (!locked && !comp.screenOff) inProcessFocus.restart()
    }

    function currentInProcessItem() {
        if (currentInProcess < 0)
            return null
        for (let i = 0; i < inProcessLoaders.count; ++i) {
            const loader = inProcessLoaders.itemAt(i)
            if (loader && loader.modelData && loader.modelData.number === currentInProcess)
                return loader.item
        }
        return null
    }

    function openSwitcher() {
        if (comp.locked || comp.screenOff) return
        quick.open = false
        switcher.openPanel()
    }

    function openMenu() {
        if (comp.locked || comp.screenOff) return
        if (comp.assistantOpen) { comp.closeAssistant(); return }
        if (comp.homeVisible) { quick.open = !quick.open; return }
        const app = comp.currentInProcessItem()
        if (app && app.openMenu) app.openMenu()
    }

    // Katip on the home screen, on an app that has an assistantTopic and over the window of an
    // installed app; the terminal has its own panel.
    property bool assistantOpen: false
    onHomeVisibleChanged: { assistantOpen = false; comp.resumeShown() }
    onCurrentInProcessChanged: assistantOpen = false
    onCurrentWindowChanged: { assistantOpen = false; comp.resumeShown() }
    onLockedChanged: { if (locked) assistantOpen = false; comp.resumeShown() }

    function toggleAssistant() {
        if (comp.assistantOpen) { comp.closeAssistant(); return }
        if (!comp.assistantTopic()) return
        quick.open = false
        comp.assistantOpen = true
    }
    function assistantTopic() {
        if (comp.homeVisible) return homeTopic.topic
        const app = comp.currentInProcessItem()
        if (app) return app.assistantTopic || null
        const tile = comp.installedApps.find((a) => a.id === comp.currentAppKey())
        const apps = tile ? comp.appsItem() : null
        return apps ? apps.topicFor(tile) : null
    }
    // The Apps screen, which knows the folders of the installed apps.
    function appsItem() {
        for (let i = 0; i < inProcessLoaders.count; ++i) {
            const loader = inProcessLoaders.itemAt(i)
            if (loader && loader.item && loader.item.topicFor) return loader.item
        }
        return null
    }
    function openFromAssistant(id) {
        comp.closeAssistant()
        if (id === "quick") quick.open = true
        else comp.openById(id)
    }
    function searchInStore(words) {
        const store = comp.currentInProcessItem()
        comp.closeAssistant()
        if (store && store.searchFor) store.searchFor(words)
    }

    function closeAssistant() {
        comp.assistantOpen = false
        if (comp.homeVisible) home.forceActiveFocus()
        else if (comp.currentInProcess >= 0) inProcessFocus.restart()
        else focusTimer.restart()
    }

    // Opens a new tab and writes the command on its line; the user presses Enter.
    function typeInTerminal(text) {
        comp.openTerminalWith("")
        const terminal = comp.currentInProcessItem()
        const session = terminal && terminal.tabs ? terminal.tabs.currentSession : null
        if (!session || typeof session.sendText !== "function") return
        typeLater.session = session
        typeLater.text = text
        typeLater.restart()
    }

    function appBack() {
        if (headsetAlert.showing && headsetAlert.keys) { headsetAlert.close(); return }
        if (comp.assistantOpen) { comp.closeAssistant(); return }
        if (comp.homeVisible) {
            if (quick.open) quick.open = false
            else home.back()
            return
        }
        const app = comp.currentInProcessItem()
        // Nothing left to close in the app: B leaves it running and shows the home screen.
        if (app && !(app.back && app.back())) comp.showHome()
    }

    function appSection(dir) {
        if (comp.homeVisible || comp.assistantOpen) return
        const app = comp.currentInProcessItem()
        if (!app) return
        if (dir < 0 && app.prevSection) app.prevSection()
        else if (dir > 0 && app.nextSection) app.nextSection()
    }

    // tabIndex >= 0 opens that tab in an in-process app.
    function activateApp(number, tabIndex) {
        const tab = (tabIndex === undefined || tabIndex === null) ? -1 : tabIndex
        if (!comp.host) { comp.showHome(); return }
        const entry = comp.host.app(number)
        if (!entry || entry.number === 0) { comp.showHome(); return }
        if (entry.qmlUrl && entry.qmlUrl.length > 0) {
            comp.showInProcess(entry)
            if (tab >= 0) {
                const current = comp.currentInProcessItem()
                if (current && typeof current.activateTab === "function")
                    current.activateTab(tab)
            }
            return
        }
        const app = comp.appById(entry.appKey)
        if (app) comp.launch(app)
    }

    // The entry of a built-in or installed app; null if it is unknown or was removed.
    function entryById(id) {
        const entry = comp.host ? comp.host.appById(id) : null
        if (entry && entry.id) return entry
        return comp.installedApps.concat(comp.storeApps).find((app) => app.id === id) || null
    }

    // The switch panel shows the last five opened apps, the newest first.
    readonly property var recentApps: {
        if (!comp.host) return []
        comp.host.apps    // the status lines and tabs come from here
        return comp.host.history.filter((id) => id !== "home")
                   .map((id) => comp.entryById(id)).filter((entry) => entry !== null).slice(0, 5)
    }

    function openById(id, tabIndex) {
        const entry = comp.entryById(id)
        if (!entry) { comp.showHome(); return }
        if (entry.community) comp.launch(entry)
        else comp.activateApp(entry.number, tabIndex)
    }

    // The page of a package in the store.
    function openStorePage(packageName) {
        comp.openById("store")
        const store = comp.currentInProcessItem()
        if (store && typeof store.openPackage === "function") store.openPackage(packageName)
    }

    function lastApp() {
        if (!comp.host) return
        comp.openById(comp.host.lastAppId(comp.currentAppId()))
    }

    function launch(app) {
        if (!app) return
        clearCrashed(app.id)
        if (app.terminal) { comp.openTerminalWith(app.command); return }
        // In-process apps are hosted in this shell; no external command.
        if (comp.host) {
            const entry = comp.host.appByKey(app.id)
            if (entry && entry.qmlUrl && entry.qmlUrl.length > 0) {
                comp.activateApp(entry.number)
                return
            }
        }
        // Switch to a window opened from this tile, if there is one.
        for (let i = 0; i < windows.count; ++i) {
            if (windows.get(i).appKey === app.id) { showWindow(i); return }
        }
        // Large games need a while; a second press must not start a second one.
        for (const pid in windowless) {
            const start = windowless[pid]
            if (start.app.id === app.id && launcher.isRunning(Number(pid)) && Date.now() - start.started < 60000) {
                //: Notification: %1 = name of an app that was started before and has no window yet
                Notifier.post(qsTr("%1 hâlâ açılıyor…").arg(qsTranslate("apps", app.title || "")), "info")
                return
            }
        }
        //: Notification: an app is starting, %1 = name of the app
        Notifier.post(qsTr("%1 açılıyor…").arg(qsTranslate("apps", app.title || "")), "info")
        const pid = launcher.launch(app.command, app.title)
        if (pid > 0) {
            launchedBy[pid] = app.id
            windowless[pid] = { app: app, started: Date.now() }
        }
    }

    // A built-in app asked for a terminal: opens a new tab in the in-process terminal, or
    // passes the command to the external konsolos-term if the module is missing.
    // With directory, the new tab opens in that folder.
    function openTerminalWith(command, directory) {
        const args = command && command.length > 0 ? command.split(" ") : []
        const entry = comp.host ? comp.host.appById("terminal") : null
        if (entry && entry.qmlUrl && entry.qmlUrl.length > 0) {
            // We open the tab here; suppress the automatic one.
            comp.suppressAutoTab = true
            comp.activateApp(entry.number)
            const current = comp.currentInProcessItem()
            comp.suppressAutoTab = false
            if (current && typeof current.newTab === "function")
                current.newTab(args, "", directory || "")
            return
        }
        const app = comp.appById("terminal")
        if (!app) return
        const copy = Object.assign({}, app)
        copy.command = command && command.length > 0 ? app.command + " " + command : app.command
        comp.launch(copy)
    }

    // The SSH app asked for a connection: opens an ssh tab in the terminal.
    // If newTab is false and there is a live tab for the alias, switches to it.
    function openSshSession(alias, newTab) {
        if (!alias || alias.length === 0)
            return
        const wantNew = (newTab === undefined || newTab === null) ? true : !!newTab
        const entry = comp.host ? comp.host.appById("terminal") : null
        if (entry && entry.qmlUrl && entry.qmlUrl.length > 0) {
            comp.suppressAutoTab = true
            comp.activateApp(entry.number)
            const current = comp.currentInProcessItem()
            comp.suppressAutoTab = false
            if (!current)
                return
            if (!wantNew && current.tabs
                    && typeof current.tabs.tabNumberForHost === "function") {
                const number = current.tabs.tabNumberForHost(alias)
                if (number > 0 && typeof current.activateTab === "function") {
                    // tabNumberForHost counts from 1, activateTab from 0.
                    current.activateTab(number - 1)
                    return
                }
            }
            if (typeof current.newTab === "function")
                current.newTab(["ssh", alias], alias)
            return
        }
        const app = comp.appById("terminal")
        if (!app) return
        const copy = Object.assign({}, app)
        copy.command = app.command + " ssh " + alias
        comp.launch(copy)
    }

    // Passes the status line and tabs of an in-process app on to the shell.
    function syncInProcessApp(id, app) {
        if (!comp.host || !id || !app)
            return
        if (app.statusText !== undefined)
            comp.host.setStatus(id, app.statusText)
        if (app.switcherTabs !== undefined)
            comp.host.setTabs(id, app.switcherTabs)
    }

    // Opens the lock screen: hides the surfaces of the apps and asks for the password.
    function lockScreen() {
        if (locked) return
        if (comp.screenOff) comp.hideScreenOff()
        quick.open = false
        switcher.closePanel()
        locked = true
        // Music alone kept the counter stopped.
        if (MediaStatus.musicPlaying) comp.restartIdle()
    }

    // The password was right, or logind sent "Unlock": only take the layer away.
    function unlockScreen() {
        if (!locked) return
        locked = false
        comp.restartIdle()
        // currentWindow is -1 for a built-in app: focus has to return to it, not to the home screen.
        if (homeVisible) home.forceActiveFocus()
        else if (currentInProcess >= 0) inProcessFocus.restart()
        else if (currentWindow >= 0) focusTimer.restart()
        else home.forceActiveFocus()
    }

    // Idle counter: restartIdle() restarts it on every input.
    function noteActivity() {
        comp.restartIdle()
    }

    function restartIdle() {
        if (comp.screenOff && comp.saverOn) return
        saverTimer.stop()
        idleTimer.stop()
        // A video and a program that fills the screen are watched without touching anything, and
        // while music plays the screen says what it is. A locked device has been put away.
        if (comp.screenOff || comp.appKindName === "console" || MediaStatus.videoPlaying
                || (MediaStatus.musicPlaying && !comp.locked)
                || (!comp.homeVisible && comp.currentFullscreen))
            return
        if (DisplaySettings.saver !== "" && DisplaySettings.saverMinutes > 0) {
            saverTimer.interval = DisplaySettings.saverMinutes * 60000
            saverTimer.start()
        }
        if (DisplaySettings.offMinutes > 0) {
            idleTimer.interval = DisplaySettings.offMinutes * 60000
            idleTimer.start()
        }
    }

    function showSaver() {
        if (comp.screenOff) return
        comp.saverOn = true
        comp.showScreenOff()
    }

    // Fn+C and the screen saver's end: the screen that is on goes off, the one that is off comes on.
    function toggleScreen() {
        if (comp.screenOff && !comp.saverOn) comp.hideScreenOff()
        else comp.showScreenOff()
    }

    // Turn the screen off: black layer + hidden content, then DPMS off after two frames or 300 ms.
    function showScreenOff() {
        if (comp.screenOff) {
            // The screen saver was on: now it is really dark.
            if (!comp.saverOn) return
            comp.saverOn = false
            idleTimer.stop()
        }
        comp.screenOff = true
        comp.offSwapCount = 0
        comp.offRetries = 0
        comp.offRetryPending = false
        comp.displayAsleep = false
        quick.open = false
        switcher.closePanel()
        if (comp.saverOn) {
            comp.waitingDpmsOff = false
        } else if (comp.realDpms || keyboardLink.canSet) {
            comp.waitingDpmsOff = true
            offFallbackTimer.restart()
        } else {
            comp.waitingDpmsOff = false
        }
        screenOffOverlay.forceActiveFocus()
    }

    // Two frames or 300 ms have passed: really switch the panel off.
    function finishScreenOff() {
        if (!comp.waitingDpmsOff)
            return
        comp.waitingDpmsOff = false
        offFallbackTimer.stop()
        if (comp.realDpms && comp.dp)
            comp.dp.setOff(true)
        keyboardLink.setBacklight(false)
        comp.displayAsleep = true
        comp.offRetries = 0
        comp.offRetryPending = false
    }

    // Wake up: DPMS on first, then the content shows and the layer goes away.
    function hideScreenOff() {
        if (!comp.screenOff)
            return
        const dark = !comp.saverOn
        if (dark && comp.realDpms && comp.dp)
            comp.dp.setOff(false)
        if (dark) keyboardLink.setBacklight(true)
        comp.waitingDpmsOff = false
        offFallbackTimer.stop()
        idleRetryTimer.stop()
        comp.displayAsleep = false
        comp.offRetries = 0
        comp.offRetryPending = false
        comp.screenOff = false
        comp.saverOn = false
        if (comp.locked)
            lockScreen.forceActiveFocus()
        else if (comp.homeVisible)
            home.forceActiveFocus()
        else if (comp.currentInProcess >= 0)
            inProcessFocus.restart()
        else if (comp.currentWindow >= 0)
            focusTimer.restart()
        comp.noteActivity()
    }

    // Counter for turning the screen off when idle.
    Timer {
        id: idleTimer
        repeat: false
        onTriggered: {
            if (comp.appKindName === "console")
                return
            if (DisplaySettings.lock && !comp.saverOn) comp.lockScreen()
            comp.showScreenOff()
        }
    }
    Timer {
        id: saverTimer
        onTriggered: {
            if (DisplaySettings.lock) comp.lockScreen()
            comp.showSaver()
        }
    }
    Connections {
        target: DisplaySettings
        function onChanged() { comp.restartIdle() }
        function onPreviewRequested() { comp.showSaver() }
        function onBrightnessRequested(percent) { keyboardLink.setBrightness(percent) }
    }
    Binding { target: DisplaySettings; property: "brightness"; value: keyboardLink.canSet ? keyboardLink.brightness : -1 }
    Connections {
        target: MediaStatus
        function onVideoPlayingChanged() { comp.restartIdle() }
        // The media keys work while the screen saver is on, so music can start and stop behind it.
        function onMusicPlayingChanged() {
            if (!comp.saverOn) {
                comp.restartIdle()
            } else if (MediaStatus.musicPlaying && !comp.locked) {
                idleTimer.stop()
            } else if (DisplaySettings.offMinutes > 0) {
                idleTimer.interval = DisplaySettings.offMinutes * 60000
                idleTimer.restart()
            }
        }
    }

    // 300 ms safety timeout while waiting for two frames.
    Timer {
        id: offFallbackTimer
        interval: 300
        repeat: false
        onTriggered: comp.finishScreenOff()
    }

    // If a frame is requested while the screen is off, repeat DPMS off 5 times, every 500 ms.
    Timer {
        id: idleRetryTimer
        interval: 500
        repeat: true
        running: comp.displayAsleep && comp.offRetryPending && comp.offRetries < 5
        onTriggered: {
            comp.offRetries++
            if (comp.realDpms && comp.dp)
                comp.dp.setOff(true)
            if (comp.offRetries >= 5)
                comp.offRetryPending = false
        }
    }

    WaylandOutput {
        id: output
        sizeFollowsWindow: true
        window: Window {
            id: win
            objectName: "shellWindow"
            width: Theme.screenWidth
            height: Theme.screenHeight
            visible: true
            color: Theme.bg
            title: "konsolos-shell"
            visibility: Qt.application.arguments.indexOf("--window") < 0 ? Window.FullScreen : Window.Windowed

            // All content is hidden while the screen is off, and no frames are requested.
            Item {
                id: contentRoot
                anchors.fill: parent
                visible: !comp.screenOff

                KStatusBar {
                    id: statusBar
                    z: 10
                    visible: !comp.currentFullscreen
                    clockEnabled: !comp.screenOff
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    app: comp.barTitle()
                    kind: comp.barKind()
                    info: sys
                    bluetoothState: headsetAlert.showing ? "lost" : bluetoothWatch.item ? bluetoothWatch.item.barState : ""
                    bluetoothBattery: bluetoothWatch.item ? bluetoothWatch.item.battery : -1
                    onHomeRequested: {
                        quick.open = false
                        switcher.closePanel()
                        comp.showHome()
                    }
                    onSwitcherRequested: comp.openSwitcher()
                }

                // App windows; a full-screen app leaves no room for the status bar.
                Item {
                    id: appArea
                    // While locked or with the screen off, apps cannot get focus, not even with Tab.
                    enabled: !comp.locked && !comp.screenOff
                    anchors { left: parent.left; right: parent.right; top: parent.top; bottom: parent.bottom
                              topMargin: comp.currentFullscreen ? 0 : statusBar.height }

                    Repeater {
                        id: surfaces
                        model: windows
                        delegate: ShellSurfaceItem {
                            id: surfaceItem
                            required property var xdgSurface
                            required property var toplevel
                            required property int index
                            anchors.fill: parent
                            shellSurface: xdgSurface
                            autoCreatePopupItems: true
                            visible: !comp.locked && !comp.homeVisible && comp.currentWindow === index
                            onSurfaceDestroyed: {
                                // This delegate goes away with its row; copy to local variables first.
                                const c = comp
                                const w = windows
                                const i = index
                                if (!c || !w) return
                                w.remove(i)
                                if (c.currentWindow >= w.count) c.currentWindow = w.count - 1
                                if (!c.homeVisible) {
                                    if (w.count > 0) c.showWindow(c.currentWindow)
                                    else c.showHome()
                                }
                            }
                        }
                    }

                    // In-process apps: stay loaded for good and wait in the background.
                    Repeater {
                        id: inProcessLoaders
                        model: comp.host ? comp.host.inProcessApps : []
                        delegate: Loader {
                            id: appLoader
                            required property var modelData
                            anchors.fill: parent
                            active: true
                            visible: !comp.homeVisible && comp.currentInProcess === modelData.number
                            source: modelData.qmlUrl
                            onLoaded: prepare()
                            onVisibleChanged: if (visible) prepare()

                            // Prepare when shown: return to the home screen when the last tab closes, open a
                            // tab in an app that has none, and report the state to the shell.
                            function prepare() {
                                const app = appLoader.item
                                if (!app)
                                    return
                                if (app.reopenOnLastClose !== undefined)
                                    app.reopenOnLastClose = false
                                if (app.assistantComponent !== undefined && !app.assistantComponent)
                                    app.assistantComponent = assistantPanelComponent
                                if (app.installedTiles !== undefined) {
                                    comp.installedApps = app.installedTiles
                                    app.allTiles = Qt.binding(() => comp.allApps)
                                    app.homeIds = Qt.binding(() => comp.homeIds)
                                    app.subtitleOf = home.subtitleFor
                                }
                                if (app.storeTiles !== undefined)
                                    comp.storeApps = app.storeTiles
                                if (appLoader.visible && app.tabs !== undefined && app.tabs
                                        && app.tabs.count === 0 && typeof app.newTab === "function"
                                        && !comp.suppressAutoTab)
                                    app.newTab()
                                comp.syncInProcessApp(appLoader.modelData.id, app)
                                if (appLoader.visible && !comp.screenOff && !comp.locked)
                                    app.forceActiveFocus()
                            }

                            // Built-in apps collect data only while they are really visible.
                            Binding {
                                target: appLoader.item
                                property: "active"
                                value: appLoader.visible && !comp.locked && !comp.screenOff
                                when: appLoader.item !== null && appLoader.item.active !== undefined
                                restoreMode: Binding.RestoreNone
                            }

                            Connections {
                                target: appLoader.item
                                ignoreUnknownSignals: true
                                function onTerminalRequested(command) { comp.openTerminalWith(command) }
                                function onTerminalAtRequested(directory) { comp.openTerminalWith("", directory) }
                                function onSshRequested(alias, newTab) { comp.openSshSession(alias, newTab) }
                                function onAllTabsClosed() { if (appLoader.visible) comp.showHome() }
                                function onAssistantRequested() { if (!comp.assistantOpen) comp.toggleAssistant() }
                                // The Apps screen
                                function onLaunchRequested(app) { comp.launch(app) }
                                function onInstalledTilesChanged() { comp.installedApps = appLoader.item.installedTiles }
                                function onStoreTilesChanged() { comp.storeApps = appLoader.item.storeTiles }
                                function onStorePageRequested(name) { comp.openStorePage(name) }
                                function onPlaceRequested(app) { comp.showHome(); home.startPlacing(app) }
                                function onHomeRequested() { comp.showHome() }
                                function onChosen(slot, app) { comp.placeOnHome(slot, app) }
                                function onLockRequested() { comp.lockScreen() }
                                function onScreenOffRequested() { comp.showScreenOff() }
                                function onStatusTextChanged() {
                                    comp.syncInProcessApp(appLoader.modelData.id, appLoader.item)
                                }
                                function onSwitcherTabsChanged() {
                                    comp.syncInProcessApp(appLoader.modelData.id, appLoader.item)
                                }
                            }
                        }
                    }

                    // The shell of a new tab needs a moment before it shows its prompt.
                    Timer {
                        id: typeLater
                        property var session: null
                        property string text: ""
                        interval: 700
                        onTriggered: { if (session) session.sendText(text); session = null }
                    }

                    Timer {
                        id: focusTimer
                        interval: 0
                        onTriggered: {
                            if (comp.locked || comp.screenOff) return
                            const item = surfaces.itemAt(comp.currentWindow)
                            if (item) item.forceActiveFocus()
                        }
                    }

                    Timer {
                        id: inProcessFocus
                        interval: 0
                        onTriggered: {
                            if (comp.locked || comp.screenOff) return
                            const app = comp.currentInProcessItem()
                            if (app && app.forceActiveFocus) app.forceActiveFocus()
                        }
                    }
                }

                // Home screen
                Rectangle {
                    anchors { left: parent.left; right: parent.right; top: statusBar.bottom; bottom: parent.bottom }
                    color: Theme.bg
                    visible: comp.homeVisible
                    enabled: !comp.locked && !comp.screenOff

                    Home {
                        id: home
                        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: hints.top }
                        info: sys
                        apps: comp.homeApps
                        host: comp.host
                        windowCounts: { windows.count; return comp.windowCounts() }
                        crashed: comp.crashedApps
                        focus: comp.homeVisible && !comp.screenOff
                        onLaunchRequested: (app) => comp.launch(app)
                        onAppsRequested: comp.openApps(-1, null)
                        onReplaceRequested: (slot, app) => comp.openApps(slot, app)
                        onPlaceRequested: (slot, app) => comp.placeOnHome(slot, app)
                    }

                    HintBar {
                        id: hints
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                        //: Start the selected app
                        KeyHint { visible: !home.placing; key: "A"; label: qsTr("Aç") }
                        KeyHint {
                            visible: !home.placing && !!comp.appsEntry && comp.appsEntry.number > 0
                            key: "X"
                            //: Opens the screen with every app
                            label: qsTr("Uygulamalar")
                        }
                        //: Changes which app stands in the selected place
                        KeyHint { visible: !home.placing; key: "Y"; label: qsTr("Değiştir") }
                        KeyHint { visible: !home.placing; key: "START"; label: qsTr("Hızlı ayarlar") }
                        KeyHint { visible: !!home.placing; key: "✛"; label: qsTr("Seç") }
                        KeyHint { visible: !!home.placing; key: "A"; label: qsTr("Buraya koy"); accent: true }
                        KeyHint { visible: !!home.placing; key: "B"; label: qsTr("Vazgeç") }
                        trailing: [ KeyHint { key: "SELECT"; label: qsTr("Geçiş") } ]
                    }
                }

                // Katip, over the app or the home screen.
                Loader {
                    id: assistantLoader
                    z: 11
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: item ? item.implicitHeight : 0
                    active: comp.assistantOpen
                    enabled: !comp.locked && !comp.screenOff
                    sourceComponent: assistantPanelComponent
                    onLoaded: {
                        assistantService.clearAnswer()
                        item.topic = comp.assistantTopic()
                        item.closeRequested.connect(comp.closeAssistant)
                        item.insertRequested.connect(comp.typeInTerminal)
                        item.openRequested.connect(comp.openFromAssistant)
                        item.searchRequested.connect(comp.searchInStore)
                        item.open()
                    }
                    // The terminal's panel must not show the answer about a screen.
                    onActiveChanged: if (!active) assistantService.clearAnswer()
                }

                QuickSettings {
                    id: quick
                    volume: soundVolume
                    keyboard: keyboardLink
                    z: 20
                    enabled: !comp.locked && !comp.screenOff
                    anchors.fill: parent
                    info: sys
                    network: quickNetwork.item
                    consoleAvailable: comp.entryById("console") !== null
                    onConsoleRequested: { quick.open = false; comp.openById("console") }
                    onOpenChanged: open ? forceActiveFocus() : home.forceActiveFocus()
                    onAssistantRequested: comp.toggleAssistant()
                    onLockRequested: {
                        quick.open = false
                        comp.lockScreen()
                    }
                    onScreenOffRequested: {
                        quick.open = false
                        comp.showScreenOff()
                    }
                    onLogoutRequested: { console.info("konsolos-shell: logout chosen in the quick settings"); Qt.quit() }
                    onMediaRequested: { quick.open = false; comp.openById("media") }
                    onPowerOffRequested: launcher.powerOff()
                    onRebootRequested: launcher.reboot()
                    onSettingsRequested: { quick.open = false; comp.openById("settings") }
                }

                NavSwitcher {
                    id: switcher
                    volume: soundVolume
                    enabled: !comp.locked && !comp.screenOff
                    anchors {
                        left: parent.left
                        right: parent.right
                        top: comp.currentFullscreen ? parent.top : statusBar.bottom
                        bottom: parent.bottom
                    }
                    host: comp.host
                    currentAppId: comp.currentAppId()
                    apps: comp.recentApps
                    windowCounts: { windows.count; return comp.windowCounts() }
                    onCloseRequested: (id) => comp.closeApp(id)
                    onActivated: (id, tabIndex) => comp.openById(id, tabIndex)
                }

                KNotification {
                    z: 30
                    topMargin: comp.currentFullscreen ? 6 : statusBar.height + 4
                }

                HeadsetAlert {
                    id: headsetAlert
                    z: 31
                    anchors { right: parent.right; rightMargin: 12; top: parent.top
                              topMargin: comp.currentFullscreen ? 6 : statusBar.height + 8 }
                    attempt: bluetoothWatch.item ? bluetoothWatch.item.attempt : 0
                    attempts: bluetoothWatch.item ? bluetoothWatch.item.retryDelays.length : 0
                    onSpeakerChosen: MediaStatus.resumePlayback()
                }

                LockScreen {
                    id: lockScreen
                    z: 40
                    anchors.fill: parent
                    info: sys
                    userName: typeof konsolosUser !== "undefined" ? konsolosUser : ""
                    locked: comp.locked
                    screenOff: comp.screenOff
                    onUnlocked: comp.unlockScreen()
                }

                LevelNote {
                    id: levelNote
                    z: 45
                    anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 44 }
                    readonly property bool light: comp.levelShown === "brightness"
                    dimmed: !levelNote.light && soundVolume.muted
                    icon: levelNote.light ? "sun" : levelNote.dimmed ? "volume-off" : "volume"
                    percent: levelNote.light ? keyboardLink.brightness : soundVolume.percent
                    valueText: levelNote.dimmed ? qsTr("sessiz") : qsTr("%%1").arg(levelNote.percent)
                }

                // General keyboard shortcuts (fallbacks); off while locked.
                Shortcut {
                    sequence: "Alt+Tab"
                    context: Qt.ApplicationShortcut
                    enabled: !comp.locked && !comp.screenOff
                    onActivated: comp.lastApp()
                }
                Shortcut {
                    sequence: "Ctrl+Shift+K"
                    context: Qt.ApplicationShortcut
                    // Off in the terminal, which handles the key itself.
                    enabled: !comp.locked && !comp.screenOff && !switcher.open && !!comp.assistantTopic()
                    onActivated: comp.toggleAssistant()
                }
                Shortcut {
                    sequence: "Ctrl+Alt+Q"; context: Qt.ApplicationShortcut
                    enabled: !comp.locked && !comp.screenOff && !comp.homeVisible && comp.currentWindow >= 0
                    onActivated: windows.get(comp.currentWindow).toplevel.sendClose()
                }

                // Moving the mouse resets the idle counter too; does not swallow keys.
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.NoButton
                    hoverEnabled: true
                    onEntered: comp.noteActivity()
                    onPositionChanged: comp.noteActivity()
                }
            }

            // Black safety layer: the content is hidden to stop frames from being requested.
            Rectangle {
                id: screenOffOverlay
                z: 50
                anchors.fill: parent
                color: "black"
                visible: comp.screenOff
                focus: visible

                Loader {
                    anchors.fill: parent
                    active: comp.saverOn && comp.screenOff
                    sourceComponent: ScreenSaver { kind: DisplaySettings.saver }
                }

                Keys.onPressed: (event) => {
                    comp.hideScreenOff()
                    event.accepted = true
                }

                MouseArea {
                    anchors.fill: parent
                    onPressed: comp.hideScreenOff()
                }
            }

            // Frame tracking: two frames when turning off, and turning off again if a frame is requested.
            Connections {
                target: win
                function onFrameSwapped() {
                    if (comp.waitingDpmsOff) {
                        comp.offSwapCount++
                        if (comp.offSwapCount >= 2)
                            comp.finishScreenOff()
                    } else if (comp.displayAsleep) {
                        comp.offRetryPending = true
                    }
                }
            }

            Component.onCompleted: home.forceActiveFocus()
        }
    }

    VolumeControl {
        id: soundVolume
        Component.onCompleted: refresh()
    }

    // The backlight.
    KeyboardLink {
        id: keyboardLink
        onBrightnessKeyUsed: comp.showLevel("brightness")
        onScreenKeyUsed: comp.toggleScreen()
    }
    // What the note on the screen is about: volume or brightness.
    property string levelShown: "volume"
    function showLevel(what) {
        comp.levelShown = what
        levelNote.show()
    }
    function changeVolume(direction) {
        soundVolume.step(direction * 5)
        comp.showLevel("volume")
    }
    Connections {
        target: MediaStatus
        function onVolumeRequested(direction) { comp.changeVolume(direction) }
    }

    Connections {
        target: comp.router
        ignoreUnknownSignals: true

        function onActivity() { comp.noteActivity() }
        function onMediaKey(direction) { MediaStatus.key(direction) }
        function onVolumeKey(direction) {
            if (direction !== 0) { comp.changeVolume(direction); return }
            soundVolume.toggleMute()
            comp.showLevel("volume")
        }
        function onBrightnessKey(direction) {
            if (!keyboardLink.canSet) return
            keyboardLink.setBrightness(keyboardLink.brightness + direction * 10)
            comp.showLevel("brightness")
        }
        function onOpenPanel() { comp.noteActivity(); comp.openSwitcher() }
        function onClosePanel() { comp.noteActivity(); switcher.closePanel() }
        function onPanelLeft() { comp.noteActivity(); switcher.step(-1) }
        function onPanelRight() { comp.noteActivity(); switcher.step(1) }
        function onPanelUp() { comp.noteActivity(); switcher.up() }
        function onPanelDown() { comp.noteActivity(); switcher.down() }
        function onVolumeStep(percent) {
            comp.noteActivity()
            // The panel shows it itself.
            switcher.open ? switcher.changeVolume(percent) : comp.changeVolume(percent > 0 ? 1 : -1)
        }
        function onPanelClose() { comp.noteActivity(); switcher.closeSelected() }
        function onPanelActivate() { comp.noteActivity(); switcher.activate() }
        function onLastApp() { comp.noteActivity(); switcher.closePanel(); comp.lastApp() }
        function onHome() {
            comp.noteActivity()
            quick.open = false
            switcher.closePanel()
            comp.showHome()
        }
        function onQuestionAccepted() { comp.noteActivity(); headsetAlert.useSpeaker() }
        function onOpenMenu() { comp.noteActivity(); comp.openMenu() }
        function onOpenSettings() { comp.noteActivity(); quick.open = false; comp.openById("settings") }
        function onBack() { comp.noteActivity(); comp.appBack() }
        function onPrevSection() { comp.noteActivity(); comp.appSection(-1) }
        function onNextSection() { comp.noteActivity(); comp.appSection(1) }
        function onSwitchToApp(number) {
            comp.noteActivity()
            // With the panel open the digits are the numbers on its tiles.
            if (switcher.open && number > 0) { switcher.activateAt(number - 1); return }
            switcher.closePanel()
            comp.activateApp(number)
        }
        function onLock() { comp.noteActivity(); comp.lockScreen() }
    }

    // logind: loginctl lock-session / unlock-session
    Connections {
        target: typeof logind !== "undefined" ? logind : null
        ignoreUnknownSignals: true

        function onLockRequested() {
            comp.lockScreen()
        }
        function onUnlockRequested() {
            comp.unlockScreen()
        }
    }

    // xdg-shell: normal windows go below the status bar, full-screen apps take all
    // of the 640x480.
    XdgShell {
        onToplevelCreated: (toplevel, xdgSurface) => {
            const client = xdgSurface.surface ? xdgSurface.surface.client : null
            const pid = client ? launcher.launchedFrom(client.processId) : -1
            const key = comp.launchedBy[pid] || toplevel.appId || "?"
            delete comp.windowless[pid]
            const x11 = comp.x11Titles[pid]
            const x11Title = x11 ? x11.title : ""     // its own title is that of the X server
            const app = comp.appForToplevel(key, toplevel.appId)
            const fullscreen = !!(app && app.fullscreen === true)
            if (fullscreen)
                toplevel.sendFullscreen(Qt.size(win.width, win.height))
            else
                toplevel.sendMaximized(Qt.size(appArea.width, appArea.height))
            windows.append({ toplevel: toplevel, xdgSurface: xdgSurface,
                             appKey: key, title: x11Title || toplevel.title || toplevel.appId || key,
                             fullscreen: fullscreen, pid: pid })
            const idx = windows.count - 1
            toplevel.titleChanged.connect(() => {
                if (x11Title) return
                for (let i = 0; i < windows.count; ++i)
                    if (windows.get(i).toplevel === toplevel) windows.setProperty(i, "title", toplevel.title)
            })
            // If the appId arrives later, match the full-screen app again.
            toplevel.appIdChanged.connect(() => {
                const i = comp.windowIndexFor(toplevel)
                if (i < 0) return
                const row = windows.get(i)
                if (row.fullscreen === true) return
                const matched = comp.appForToplevel(row.appKey, toplevel.appId)
                if (!matched || matched.fullscreen !== true) return
                toplevel.sendFullscreen(Qt.size(win.width, win.height))
                windows.setProperty(i, "fullscreen", true)
                windows.setProperty(i, "appKey", matched.id)
                if (comp.currentWindow === i) comp.currentFullscreen = true
            })
            comp.showWindow(idx)
        }
    }

    // Tells clients that the shell draws the window frames (frameless windows).
    XdgDecorationManagerV1 { preferredMode: XdgToplevel.ServerSideDecoration }
}
