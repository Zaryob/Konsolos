import QtQuick
import QtQuick.Window
import QtWayland.Compositor
import QtWayland.Compositor.XdgShell
import PT35
import PT35.Shell

// pt35-shell: Wayland kompozitörü + ana ekran.
// Uygulamalar (foot, pt35-retro, Qt/GTK uygulamaları) bu kompozitörün
// istemcisi olarak açılır. Normal pencereler durum çubuğunun altında,
// tam ekran uygulamalar tüm ekranda gösterilir.
//
// Sistem hareketleri (src/gesturefilter.cpp):
//   SELECT uzun basış            her yerden ana ekran
//   SELECT basılı + sol/sağ      pencere seçici
//   START uzun basış             hızlı ayarlar
//   SELECT / START kısa basış    ana ekranda retro / hızlı ayarlar
//   Meta+L                       ekranı kilitle
// Klavye yedekleri (kabuk her zaman yakalar):
//   Ctrl+Alt+H / Super+Esc   ana ekrana dön
//   Alt+Tab                  açık pencereler arasında geç
//   Ctrl+Alt+Q               öndeki pencereyi kapat
// Ana ekrandayken:
//   ok tuşları + Enter, 1-6   uygulama aç
WaylandCompositor {
    id: comp
    socketName: "pt35-0"

    property bool homeVisible: true
    property int currentWindow: -1
    property bool currentFullscreen: false
    property bool locked: false
    property var launchedBy: ({})    // pid -> apps.json kimliği
    property var crashedApps: ({})   // apps.json kimliği -> çöktü
    property int crashRevision: 0
    // main.cpp'deki GestureFilter; QML tek başına yüklendiğinde null olur.
    property var gestureTarget: typeof gestures !== "undefined" ? gestures : null

    // İstemcilere gönderilen klavye düzeni kabuğunkiyle aynı olmalı; yoksa
    // Wayland istemcileri ABD düzeninde açılır. Boş değerler Qt varsayılanı.
    Component.onCompleted: {
        if (typeof pt35Xkb === "undefined" || !pt35Xkb) return
        const keymap = comp.defaultSeat.keymap
        if (pt35Xkb.layout) keymap.layout = pt35Xkb.layout
        if (pt35Xkb.variant) keymap.variant = pt35Xkb.variant
        if (pt35Xkb.options) keymap.options = pt35Xkb.options
        if (pt35Xkb.model) keymap.model = pt35Xkb.model
    }

    SystemInfo { id: sys }
    Launcher {
        id: launcher
        socketName: comp.socketName
        onLaunchFailed: (title, reason) =>
            toast.show(qsTr("%1 açılamadı: %2").arg(qsTranslate("apps", title)).arg(reason), true)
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
        toast.show(qsTr("%1 çöktü").arg(name), true)
    }

    function showHome() {
        homeVisible = true
        currentFullscreen = false
        if (!locked) home.forceActiveFocus()
    }

    function showWindow(index) {
        if (index < 0 || index >= windows.count) { showHome(); return }
        currentWindow = index
        homeVisible = false
        currentFullscreen = windows.get(index).fullscreen === true
        if (!locked) focusTimer.restart()
    }

    function launch(app) {
        if (!app) return
        clearCrashed(app.id)
        // Bu kutudan açılmış bir pencere varsa ona geç.
        for (let i = 0; i < windows.count; ++i) {
            if (windows.get(i).appKey === app.id) { showWindow(i); return }
        }
        //: Bildirim: uygulama başlatılıyor, %1 = uygulama adı
        toast.show(qsTr("%1 açılıyor…").arg(qsTranslate("apps", app.title || "")), false)
        const pid = launcher.launch(app.command, app.title)
        if (pid > 0) launchedBy[pid] = app.id
    }

    function cycleWindows() {
        if (windows.count === 0) { showHome(); return }
        if (homeVisible) { showWindow(Math.max(0, currentWindow)); return }
        if (currentWindow + 1 < windows.count) showWindow(currentWindow + 1)
        else showHome()
    }

    // Kilit ekranını açar: uygulama yüzeyleri gizlenir, parola sorulur.
    function lockScreen() {
        if (locked) return
        quick.open = false
        switcher.cancel()
        locked = true
    }

    // Parola doğrulandı ya da logind "Unlock" gönderdi: yalnızca katmanı kaldır.
    function unlockScreen() {
        if (!locked) return
        locked = false
        if (homeVisible || currentWindow < 0) home.forceActiveFocus()
        else focusTimer.restart()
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
            title: "pt35-shell"
            visibility: Qt.application.arguments.indexOf("--window") < 0 ? Window.FullScreen : Window.Windowed

            StatusBar {
                id: statusBar
                z: 10
                visible: !comp.currentFullscreen
                anchors { left: parent.left; right: parent.right; top: parent.top }
                info: sys
                title: comp.homeVisible || comp.currentWindow < 0 ? "pt35"
                     : "pt35 › " + (windows.get(comp.currentWindow) ? windows.get(comp.currentWindow).title : "")
            }

            // Uygulama pencereleri; tam ekran uygulamada durum çubuğu payı kalmaz.
            Item {
                id: appArea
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
                Timer {
                    id: focusTimer
                    interval: 0
                    onTriggered: {
                        if (comp.locked) return
                        const item = surfaces.itemAt(comp.currentWindow)
                        if (item) item.forceActiveFocus()
                    }
                }
            }

            // Ana ekran
            Rectangle {
                anchors { left: parent.left; right: parent.right; top: statusBar.bottom; bottom: parent.bottom }
                color: Theme.bg
                visible: comp.homeVisible

                Home {
                    id: home
                    anchors { left: parent.left; right: parent.right; top: parent.top; bottom: hints.top }
                    info: sys
                    apps: launcher.apps
                    windowCounts: { windows.count; return comp.windowCounts() }
                    crashed: { comp.crashRevision; return comp.crashedMap() }
                    focus: comp.homeVisible
                    onLaunchRequested: (app) => comp.launch(app)
                }

                HintBar {
                    id: hints
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    KeyHint { key: "✛"; label: qsTr("Seç") }
                    //: Seçili uygulamayı başlat
                    KeyHint { key: "A"; label: qsTr("Aç") }
                    KeyHint { key: "1–6"; label: qsTr("Kısayol") }
                    KeyHint { key: "START"; label: qsTr("Hızlı ayarlar") }
                    trailing: [ KeyHint { key: "SELECT"; label: qsTr("Konsol") } ]
                }
            }

            QuickSettings {
                id: quick
                z: 20
                anchors.fill: parent
                info: sys
                onOpenChanged: open ? forceActiveFocus() : home.forceActiveFocus()
                onLockRequested: {
                    quick.open = false
                    comp.lockScreen()
                }
                onLogoutRequested: Qt.quit()
                onPowerOffRequested: launcher.powerOff()
                onRebootRequested: launcher.reboot()
            }

            WindowSwitcher {
                id: switcher
                z: 25
                anchors.fill: parent
                windowsModel: windows
                currentWindow: comp.currentWindow
                homeVisible: comp.homeVisible
                onActivated: (index) => {
                    quick.open = false
                    if (index < 0) comp.showHome()
                    else comp.showWindow(index)
                }
            }

            Toast {
                id: toast
                z: 30
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 44 }
            }

            LockScreen {
                id: lockScreen
                z: 40
                anchors.fill: parent
                info: sys
                userName: typeof pt35User !== "undefined" ? pt35User : ""
                locked: comp.locked
                onUnlocked: comp.unlockScreen()
            }

            // Genel klavye kısayolları (yedek); kilitliyken çalışmaz.
            Shortcut { sequences: ["Ctrl+Alt+H", "Meta+Escape"]; context: Qt.ApplicationShortcut; enabled: !comp.locked; onActivated: { quick.open = false; comp.showHome() } }
            Shortcut { sequence: "Alt+Tab"; context: Qt.ApplicationShortcut; enabled: !comp.locked; onActivated: comp.cycleWindows() }
            Shortcut {
                sequence: "Ctrl+Alt+Q"; context: Qt.ApplicationShortcut
                enabled: !comp.locked && !comp.homeVisible && comp.currentWindow >= 0
                onActivated: windows.get(comp.currentWindow).toplevel.sendClose()
            }

            Component.onCompleted: home.forceActiveFocus()
        }
    }

    // Kabuk ana ekranı önde mi; hareketler SELECT/START'ı buna göre yutar.
    Binding {
        target: comp.gestureTarget
        property: "homeVisible"
        value: comp.homeVisible
        when: comp.gestureTarget !== null
        restoreMode: Binding.RestoreNone
    }

    Connections {
        target: comp.gestureTarget
        ignoreUnknownSignals: true

        function onHomeRequested() {
            if (comp.locked) return
            quick.open = false
            switcher.cancel()
            comp.showHome()
        }
        function onQuickSettingsRequested() {
            if (comp.locked) return
            quick.open = true
        }
        function onLockRequested() {
            if (comp.locked) return
            comp.lockScreen()
        }
        function onSelectShortPressed() {
            if (comp.locked || quick.open) return
            comp.launch(comp.appById("retro"))
        }
        function onStartShortPressed() {
            if (comp.locked) return
            quick.open = !quick.open
        }
        function onSwitcherStep(dir) {
            if (comp.locked) return
            switcher.step(dir)
        }
        function onSwitcherCommit() {
            if (comp.locked) return
            switcher.commit()
        }
        function onSwitcherCancel() {
            if (comp.locked) return
            switcher.cancel()
        }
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
