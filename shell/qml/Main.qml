import QtQuick
import QtQuick.Window
import QtWayland.Compositor
import QtWayland.Compositor.XdgShell
import Konsolos.Common
import Konsolos.Shell
import Konsolos.Assistant
import Konsolos.Media

// konsolos-shell: Wayland kompozitörü + ana ekran.
// Tuşlar InputRouter'da (src/inputrouter_logic.cpp):
//   SELECT kısa geçiş paneli, iki kez son uygulama, basılı ana ekran
//   START o uygulamanın menüsü (ana ekranda hızlı ayarlar)
//   A onayla, B geri, L/R bölüm; X/Y uygulamaya gider
//   Ctrl+Shift+Space panel, Ctrl+Shift+0…6 uygulama, Meta+L kilit
// Yedekler: Alt+Tab son uygulama, Ctrl+Alt+Q öndeki pencereyi kapat
WaylandCompositor {
    id: comp
    socketName: "konsolos-0"

    property bool homeVisible: true
    property int currentWindow: -1
    property int currentInProcess: -1
    property bool currentFullscreen: false
    property bool locked: false

    // Ekranı kapatma: screenOff niyeti, DPMS durumu ve geçiş zamanlaması.
    property bool screenOff: false
    property bool displayAsleep: false
    property bool waitingDpmsOff: false
    property int offSwapCount: 0
    property int offRetries: 0
    property bool offRetryPending: false

    // Açılış anında "0 sekme → newTab()" oto davranışını geçici kapatır.
    property bool suppressAutoTab: false
    property var launchedBy: ({})    // pid -> apps.json kimliği
    property var crashedApps: ({})   // apps.json kimliği -> çöktü
    property int crashRevision: 0

    // main.cpp bağlam özellikleri; QML tek başına yüklendiğinde null olur.
    readonly property var router: typeof inputRouter !== "undefined" ? inputRouter : null
    readonly property var host: typeof appHost !== "undefined" ? appHost : null
    readonly property var dp: typeof displayPower !== "undefined" ? displayPower : null
    readonly property bool realDpms: dp !== null && dp.available === true

    // ~/.config/konsolos/konsolos.conf [display] off_after_minutes; 0 = never.
    readonly property real idleMinutes: typeof konsolosIdleMinutes !== "undefined" ? konsolosIdleMinutes : 0

    readonly property string appKindName: {
        if (comp.homeVisible)
            return "home"
        if (comp.currentInProcess >= 0)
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
        // Ekran kapalıyken de hiçbir tuş yorumlanmaz; SELECT ve START ekranı uyandırır.
        value: comp.locked || comp.screenOff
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
    onScreenOffChanged: comp.restartIdle()

    // İstemcilere gönderilen klavye düzeni kabuğunkiyle aynı olmalı; yoksa
    // Wayland istemcileri ABD düzeninde açılır. Boş değerler Qt varsayılanı.
    Component.onCompleted: {
        comp.restartIdle()
        if (typeof konsolosXkb === "undefined" || !konsolosXkb) return
        const keymap = comp.defaultSeat.keymap
        if (konsolosXkb.layout) keymap.layout = konsolosXkb.layout
        if (konsolosXkb.variant) keymap.variant = konsolosXkb.variant
        if (konsolosXkb.options) keymap.options = konsolosXkb.options
        if (konsolosXkb.model) keymap.model = konsolosXkb.model
    }

    SystemInfo { id: sys }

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
        onAppExited: (pid, exitCode, crashed) => comp.handleAppExited(pid, crashed)
    }

    ListModel { id: windows }   // { toplevel, xdgSurface, appKey, title, fullscreen }

    // apps.json kaydı (kimliğe göre)
    function appById(id) {
        const list = launcher.apps
        for (let i = 0; i < list.length; ++i) {
            if (list[i] && list[i].id === id) return list[i]
        }
        return null
    }

    // Toplevel için apps.json kaydı: önce kimlik anahtarı, sonra istemcinin appId'si.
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

    // Verilen toplevel'ın windows modelindeki satırı; yoksa -1.
    function windowIndexFor(toplevel) {
        for (let i = 0; i < windows.count; ++i) {
            if (windows.get(i).toplevel === toplevel) return i
        }
        return -1
    }

    // Kutu kimliği -> açık pencere sayısı
    function windowCounts() {
        const counts = {}
        for (let i = 0; i < windows.count; ++i) {
            const id = windows.get(i).appKey
            counts[id] = (counts[id] || 0) + 1
        }
        return counts
    }

    // Kutu kimliği -> çöktü. Kopya döner ki bağlama yeniden değerlendirilsin.
    function crashedMap() {
        const copy = {}
        for (const id in crashedApps) {
            if (crashedApps[id]) copy[id] = true
        }
        return copy
    }

    function markCrashed(id) {
        if (crashedApps[id]) return
        crashedApps[id] = true
        crashRevision++
    }

    function clearCrashed(id) {
        if (!crashedApps[id]) return
        delete crashedApps[id]
        crashRevision++
    }

    // Süreç bittiğinde: kutudan açılmışsa çökme durumunu kutuya işle.
    function handleAppExited(pid, crashed) {
        const id = launchedBy[pid]
        if (id === undefined) return
        delete launchedBy[pid]
        if (!crashed) return
        markCrashed(id)
        const app = appById(id)
        const name = app && app.title ? qsTranslate("apps", app.title) : id
        //: Bildirim: uygulama beklenmedik şekilde kapandı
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
        if (comp.homeVisible) { quick.open = !quick.open; return }
        const app = comp.currentInProcessItem()
        if (app && app.openMenu) app.openMenu()
    }

    function appBack() {
        if (comp.homeVisible) {
            if (quick.open) quick.open = false
            return
        }
        const app = comp.currentInProcessItem()
        if (app && app.back) app.back()
    }

    function appSection(dir) {
        // On the home screen L/R turn its pages.
        if (comp.homeVisible) {
            home.setPage(home.page + (dir < 0 ? -1 : 1))
            return
        }
        const app = comp.currentInProcessItem()
        if (!app) return
        if (dir < 0 && app.prevSection) app.prevSection()
        else if (dir > 0 && app.nextSection) app.nextSection()
    }

    // tabIndex >= 0 ise süreç içi uygulamada o sekme açılır.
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

    function lastApp() {
        if (!comp.host) return
        const id = comp.host.lastAppId(comp.currentAppId())
        if (!id || id === "home") { comp.showHome(); return }
        const entry = comp.host.appById(id)
        if (entry) comp.activateApp(entry.number)
    }

    function launch(app) {
        if (!app) return
        clearCrashed(app.id)
        // In-process apps are hosted in this shell; no external command.
        if (comp.host) {
            const entry = comp.host.appByKey(app.id)
            if (entry && entry.qmlUrl && entry.qmlUrl.length > 0) {
                comp.activateApp(entry.number)
                return
            }
        }
        // Bu kutudan açılmış bir pencere varsa ona geç.
        for (let i = 0; i < windows.count; ++i) {
            if (windows.get(i).appKey === app.id) { showWindow(i); return }
        }
        //: Bildirim: uygulama başlatılıyor, %1 = uygulama adı
        Notifier.post(qsTr("%1 açılıyor…").arg(qsTranslate("apps", app.title || "")), "info")
        const pid = launcher.launch(app.command, app.title)
        if (pid > 0) launchedBy[pid] = app.id
    }

    // Kabuk içi uygulama terminal istedi: süreç içi terminalde yeni sekme açar,
    // modül yoksa komutu dış konsolos-term'e ekler.
    // directory verilirse yeni sekme o klasörde açılır.
    function openTerminalWith(command, directory) {
        const args = command && command.length > 0 ? command.split(" ") : []
        const entry = comp.host ? comp.host.appById("terminal") : null
        if (entry && entry.qmlUrl && entry.qmlUrl.length > 0) {
            // Sekmeyi burada açacağız; oto sekmeyi bastır.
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

    // SSH uygulaması bağlantı istedi: terminalde ssh sekmesi açar.
    // newTab false ise aynı alias için canlı sekme varsa ona geçer.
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
                    // tabNumberForHost 1 tabanlı sayı döner; activateTab 0 tabanlı.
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

    // Süreç içi uygulamanın durum satırını ve sekme listesini kabuğa aktar.
    function syncInProcessApp(id, app) {
        if (!comp.host || !id || !app)
            return
        if (app.statusText !== undefined)
            comp.host.setStatus(id, app.statusText)
        if (app.switcherTabs !== undefined)
            comp.host.setTabs(id, app.switcherTabs)
    }

    // Kilit ekranını açar: uygulama yüzeyleri gizlenir, parola sorulur.
    function lockScreen() {
        if (locked) return
        if (comp.screenOff) comp.hideScreenOff()
        quick.open = false
        switcher.closePanel()
        locked = true
    }

    // Parola doğrulandı ya da logind "Unlock" gönderdi: yalnızca katmanı kaldır.
    function unlockScreen() {
        if (!locked) return
        locked = false
        // Kabuk içi uygulamada currentWindow -1'dir: odak ona dönmeli, ana ekrana değil.
        if (homeVisible) home.forceActiveFocus()
        else if (currentInProcess >= 0) inProcessFocus.restart()
        else if (currentWindow >= 0) focusTimer.restart()
        else home.forceActiveFocus()
    }

    // Boşta kalma sayacı: son girişten itibaren restartIdle() yeniden başlatır.
    function noteActivity() {
        comp.restartIdle()
    }

    function restartIdle() {
        if (comp.idleMinutes <= 0 || comp.screenOff || comp.appKindName === "console") {
            idleTimer.stop()
            return
        }
        idleTimer.interval = comp.idleMinutes * 60000
        idleTimer.restart()
    }

    // Ekranı kapat: siyah katman + içeriği gizle, iki kare ya da 300 ms sonra DPMS off.
    function showScreenOff() {
        if (comp.screenOff)
            return
        comp.screenOff = true
        comp.offSwapCount = 0
        comp.offRetries = 0
        comp.offRetryPending = false
        comp.displayAsleep = false
        quick.open = false
        switcher.closePanel()
        if (comp.realDpms) {
            comp.waitingDpmsOff = true
            offFallbackTimer.restart()
        } else {
            comp.waitingDpmsOff = false
        }
        screenOffOverlay.forceActiveFocus()
    }

    // İki kare ya da 300 ms doldu: paneli gerçekten kapat.
    function finishScreenOff() {
        if (!comp.waitingDpmsOff)
            return
        comp.waitingDpmsOff = false
        offFallbackTimer.stop()
        if (comp.realDpms && comp.dp)
            comp.dp.setOff(true)
        comp.displayAsleep = true
        comp.offRetries = 0
        comp.offRetryPending = false
    }

    // Uyandır: önce DPMS on, sonra içerik görünür ve katman gizlenir.
    function hideScreenOff() {
        if (!comp.screenOff)
            return
        if (comp.realDpms && comp.dp)
            comp.dp.setOff(false)
        comp.waitingDpmsOff = false
        offFallbackTimer.stop()
        idleRetryTimer.stop()
        comp.displayAsleep = false
        comp.offRetries = 0
        comp.offRetryPending = false
        comp.screenOff = false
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

    // Boşta kapanma sayacı.
    Timer {
        id: idleTimer
        repeat: false
        onTriggered: {
            if (comp.appKindName === "console")
                return
            comp.showScreenOff()
        }
    }

    // İki kare beklenirken 300 ms güvenlik zaman aşımı.
    Timer {
        id: offFallbackTimer
        interval: 300
        repeat: false
        onTriggered: comp.finishScreenOff()
    }

    // Kare istendiği hâlde ekran kapalıysa DPMS off'u 5 kez 500 ms'de bir yinele.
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

            // Ekran kapalıyken tüm içerik gizlenir; kare istenmez.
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
                    onHomeRequested: {
                        quick.open = false
                        switcher.closePanel()
                        comp.showHome()
                    }
                    onSwitcherRequested: comp.openSwitcher()
                }

                // Uygulama pencereleri; tam ekran uygulamada durum çubuğu payı kalmaz.
                Item {
                    id: appArea
                    // Kilitliyken ya da ekran kapalıyken uygulamalar Tab'la bile odak alamaz.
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
                                // Satır silinince bu temsilci yok olur; önce yerel değişkenlere al.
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

                    // Süreç içi uygulamalar: yaşam boyu yüklü kalır, arkada bekler.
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

                            // Görünürken hazırla: son sekme kapanınca ana ekrana dön,
                            // boş kalan uygulamaya bir sekme aç, durumu kabuğa bildir.
                            function prepare() {
                                const app = appLoader.item
                                if (!app)
                                    return
                                if (app.reopenOnLastClose !== undefined)
                                    app.reopenOnLastClose = false
                                if (app.assistantComponent !== undefined && !app.assistantComponent)
                                    app.assistantComponent = assistantPanelComponent
                                if (app.builtinApps !== undefined)
                                    app.builtinApps = launcher.apps
                                if (appLoader.visible && app.tabs !== undefined && app.tabs
                                        && app.tabs.count === 0 && typeof app.newTab === "function"
                                        && !comp.suppressAutoTab)
                                    app.newTab()
                                comp.syncInProcessApp(appLoader.modelData.id, app)
                                if (appLoader.visible && !comp.screenOff && !comp.locked)
                                    app.forceActiveFocus()
                            }

                            // Kabuk içi uygulamalar yalnızca gerçekten görünürken veri toplar.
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
                                // "Uygulamalar" starts built-in and community apps.
                                function onLaunchBuiltin(app) { comp.launch(app) }
                                function onLaunchCommunity(id, command, title) {
                                    comp.launch({ "id": "app:" + id, "title": title, "command": command })
                                }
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

                // Ana ekran
                Rectangle {
                    anchors { left: parent.left; right: parent.right; top: statusBar.bottom; bottom: parent.bottom }
                    color: Theme.bg
                    visible: comp.homeVisible
                    enabled: !comp.locked && !comp.screenOff

                    Home {
                        id: home
                        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: hints.top }
                        info: sys
                        apps: launcher.apps
                        host: comp.host
                        windowCounts: { windows.count; return comp.windowCounts() }
                        crashed: { comp.crashRevision; return comp.crashedMap() }
                        focus: comp.homeVisible && !comp.screenOff
                        onLaunchRequested: (app) => comp.launch(app)
                    }

                    HintBar {
                        id: hints
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                        KeyHint { key: "✛"; label: qsTr("Seç") }
                        //: Seçili uygulamayı başlat
                        KeyHint { key: "A"; label: qsTr("Aç") }
                        KeyHint { key: "1–8"; label: qsTr("Kısayol") }
                        KeyHint { key: "START"; label: qsTr("Hızlı ayarlar") }
                        trailing: [ KeyHint { key: "SELECT"; label: qsTr("Geçiş") } ]
                    }
                }

                QuickSettings {
                    id: quick
                    z: 20
                    enabled: !comp.locked && !comp.screenOff
                    anchors.fill: parent
                    info: sys
                    onOpenChanged: open ? forceActiveFocus() : home.forceActiveFocus()
                    onLockRequested: {
                        quick.open = false
                        comp.lockScreen()
                    }
                    onScreenOffRequested: {
                        quick.open = false
                        comp.showScreenOff()
                    }
                    onLogoutRequested: Qt.quit()
                    onPowerOffRequested: launcher.powerOff()
                    onRebootRequested: launcher.reboot()
                }

                NavSwitcher {
                    id: switcher
                    enabled: !comp.locked && !comp.screenOff
                    anchors {
                        left: parent.left
                        right: parent.right
                        top: comp.currentFullscreen ? parent.top : statusBar.bottom
                        bottom: parent.bottom
                    }
                    host: comp.host
                    currentAppId: comp.currentAppId()
                    onActivated: (number, tabIndex) => comp.activateApp(number, tabIndex)
                }

                KNotification {
                    z: 30
                    topMargin: comp.currentFullscreen ? 6 : statusBar.height + 4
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

                // Genel klavye kısayolları (yedek); kilitliyken çalışmaz.
                Shortcut {
                    sequence: "Alt+Tab"
                    context: Qt.ApplicationShortcut
                    enabled: !comp.locked && !comp.screenOff
                    onActivated: comp.lastApp()
                }
                Shortcut {
                    sequence: "Ctrl+Alt+Q"; context: Qt.ApplicationShortcut
                    enabled: !comp.locked && !comp.screenOff && !comp.homeVisible && comp.currentWindow >= 0
                    onActivated: windows.get(comp.currentWindow).toplevel.sendClose()
                }

                // Fare hareketi de boşta sayacını sıfırlar; tuşları yutmaz.
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.NoButton
                    hoverEnabled: true
                    onEntered: comp.noteActivity()
                    onPositionChanged: comp.noteActivity()
                }
            }

            // Siyah güvenlik katmanı: kare istemini durdurmak için içerik gizlenir.
            Rectangle {
                id: screenOffOverlay
                z: 50
                anchors.fill: parent
                color: "black"
                visible: comp.screenOff
                focus: visible

                Keys.onPressed: (event) => {
                    comp.hideScreenOff()
                    event.accepted = true
                }

                MouseArea {
                    anchors.fill: parent
                    onPressed: comp.hideScreenOff()
                }
            }

            // Kare takibi: kapanışta iki kare, uyanıkken kare istenirse yeniden kapat.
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

    Connections {
        target: comp.router
        ignoreUnknownSignals: true

        function onActivity() { comp.noteActivity() }
        function onOpenPanel() { comp.noteActivity(); comp.openSwitcher() }
        function onClosePanel() { comp.noteActivity(); switcher.closePanel() }
        function onPanelLeft() { comp.noteActivity(); switcher.step(-1) }
        function onPanelRight() { comp.noteActivity(); switcher.step(1) }
        function onPanelUp() { comp.noteActivity(); switcher.up() }
        function onPanelDown() { comp.noteActivity(); switcher.down() }
        function onPanelActivate() { comp.noteActivity(); switcher.activate() }
        function onLastApp() { comp.noteActivity(); switcher.closePanel(); comp.lastApp() }
        function onHome() {
            comp.noteActivity()
            quick.open = false
            switcher.closePanel()
            comp.showHome()
        }
        function onOpenMenu() { comp.noteActivity(); comp.openMenu() }
        function onBack() { comp.noteActivity(); comp.appBack() }
        function onPrevSection() { comp.noteActivity(); comp.appSection(-1) }
        function onNextSection() { comp.noteActivity(); comp.appSection(1) }
        function onSwitchToApp(number) {
            comp.noteActivity()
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

    // xdg-shell: normal pencereler durum çubuğunun altına, tam ekran
    // uygulamalar 640x480'in tamamına yerleştirilir.
    XdgShell {
        onToplevelCreated: (toplevel, xdgSurface) => {
            const client = xdgSurface.surface ? xdgSurface.surface.client : null
            const pid = client ? client.processId : -1
            const key = comp.launchedBy[pid] || toplevel.appId || "?"
            const app = comp.appForToplevel(key, toplevel.appId)
            const fullscreen = !!(app && app.fullscreen === true)
            if (fullscreen)
                toplevel.sendFullscreen(Qt.size(win.width, win.height))
            else
                toplevel.sendMaximized(Qt.size(appArea.width, appArea.height))
            windows.append({ toplevel: toplevel, xdgSurface: xdgSurface,
                             appKey: key, title: toplevel.title || toplevel.appId || key,
                             fullscreen: fullscreen })
            const idx = windows.count - 1
            toplevel.titleChanged.connect(() => {
                for (let i = 0; i < windows.count; ++i)
                    if (windows.get(i).toplevel === toplevel) windows.setProperty(i, "title", toplevel.title)
            })
            // appId sonradan gelirse tam ekran uygulamasını yeniden eşle.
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

    // İstemcilere pencere çerçevesini kabuğun çizdiğini söyler (çerçevesiz pencere).
    XdgDecorationManagerV1 { preferredMode: XdgToplevel.ServerSideDecoration }
}
