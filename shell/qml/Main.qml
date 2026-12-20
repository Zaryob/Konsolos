import QtQuick
import QtQuick.Window
import QtWayland.Compositor
import QtWayland.Compositor.XdgShell
import PT35
import PT35.Shell

// pt35-shell: Wayland kompozitörü + ana ekran.
// Uygulamalar (foot, RetroArch, Qt/GTK uygulamaları) bu kompozitörün
// istemcisi olarak açılır ve durum çubuğunun altında tam boy gösterilir.
//
// Kısayollar (kabuk her zaman yakalar):
//   Ctrl+Alt+H / Super+Esc   ana ekrana dön
//   Alt+Tab                  açık pencereler arasında geç
//   Ctrl+Alt+Q               öndeki pencereyi kapat
// Ana ekrandayken:
//   ok tuşları + Enter, 1-6   uygulama aç
//   START (Pause)             hızlı ayarlar
//   SELECT (Print/SysRq)      konsol modu
WaylandCompositor {
    id: comp
    socketName: "pt35-0"

    property bool homeVisible: true
    property bool retroVisible: false
    property int currentWindow: -1
    property var launchedBy: ({})   // pid -> apps.json kimliği

    SystemInfo { id: sys }
    Launcher {
        id: launcher
        socketName: comp.socketName
        onLaunchFailed: (title, reason) => toast.show(title + " açılamadı: " + reason, true)
    }

    ListModel { id: windows }   // { toplevel, xdgSurface, appKey, title }

    // Kutu kimliği -> açık pencere sayısı
    function windowCounts() {
        const counts = {}
        for (let i = 0; i < windows.count; ++i) {
            const id = windows.get(i).appKey
            counts[id] = (counts[id] || 0) + 1
        }
        return counts
    }

    function showHome() {
        homeVisible = true
        retroVisible = false
        home.forceActiveFocus()
    }

    function showWindow(index) {
        if (index < 0 || index >= windows.count) { showHome(); return }
        currentWindow = index
        homeVisible = false
        retroVisible = false
        focusTimer.restart()
    }

    function launch(app) {
        if (!app) return
        if (app.special === "retro") {
            homeVisible = false
            retroVisible = true
            retro.forceActiveFocus()
            return
        }
        // Bu kutudan açılmış bir pencere varsa ona geç.
        for (let i = 0; i < windows.count; ++i) {
            if (windows.get(i).appKey === app.id) { showWindow(i); return }
        }
        toast.show(app.title + " açılıyor…", false)
        const pid = launcher.launch(app.command, app.title)
        if (pid > 0) launchedBy[pid] = app.id
    }

    function cycleWindows() {
        if (windows.count === 0) { showHome(); return }
        if (homeVisible || retroVisible) { showWindow(Math.max(0, currentWindow)); return }
        if (currentWindow + 1 < windows.count) showWindow(currentWindow + 1)
        else showHome()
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
                anchors { left: parent.left; right: parent.right; top: parent.top }
                info: sys
                title: comp.retroVisible ? "KONSOL"
                     : comp.homeVisible || comp.currentWindow < 0 ? "pt35"
                     : "pt35 › " + (windows.get(comp.currentWindow) ? windows.get(comp.currentWindow).title : "")
                titleColor: comp.retroVisible ? Theme.retroAccent : Theme.accent
            }

            // Uygulama pencereleri
            Item {
                id: appArea
                anchors { left: parent.left; right: parent.right; top: statusBar.bottom; bottom: parent.bottom }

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
                        visible: !comp.homeVisible && !comp.retroVisible && comp.currentWindow === index
                        onSurfaceDestroyed: {
                            windows.remove(index)
                            if (comp.currentWindow >= windows.count) comp.currentWindow = windows.count - 1
                            if (!comp.homeVisible && !comp.retroVisible) {
                                if (windows.count > 0) comp.showWindow(comp.currentWindow)
                                else comp.showHome()
                            }
                        }
                    }
                }
                Timer {
                    id: focusTimer
                    interval: 0
                    onTriggered: {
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
                    focus: comp.homeVisible
                    onLaunchRequested: (app) => comp.launch(app)
                }

                HintBar {
                    id: hints
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    KeyHint { key: "✛"; label: "Seç" }
                    KeyHint { key: "A"; label: "Aç" }
                    KeyHint { key: "1–6"; label: "Kısayol" }
                    KeyHint { key: "START"; label: "Hızlı ayarlar" }
                    trailing: [ KeyHint { key: "SELECT"; label: "Konsol" } ]
                }
            }

            RetroScreen {
                id: retro
                anchors { left: parent.left; right: parent.right; top: statusBar.bottom; bottom: parent.bottom }
                visible: comp.retroVisible
                onBackRequested: comp.showHome()
                onRetroarchRequested: comp.launch({ id: "retroarch", title: "RetroArch", command: "retroarch" })
            }

            QuickSettings {
                id: quick
                z: 20
                anchors.fill: parent
                info: sys
                onOpenChanged: open ? forceActiveFocus() : home.forceActiveFocus()
                onLogoutRequested: Qt.quit()
                onPowerOffRequested: launcher.powerOff()
                onRebootRequested: launcher.reboot()
            }

            Toast {
                id: toast
                z: 30
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 44 }
            }

            // Genel kısayollar
            Shortcut { sequences: ["Ctrl+Alt+H", "Meta+Escape"]; context: Qt.ApplicationShortcut; onActivated: { quick.open = false; comp.showHome() } }
            Shortcut { sequence: "Alt+Tab"; context: Qt.ApplicationShortcut; onActivated: comp.cycleWindows() }
            Shortcut {
                sequence: "Ctrl+Alt+Q"; context: Qt.ApplicationShortcut
                enabled: !comp.homeVisible && comp.currentWindow >= 0
                onActivated: windows.get(comp.currentWindow).toplevel.sendClose()
            }
            // START ve SELECT yalnızca ana ekranda kabuğa ait; uygulamadayken
            // oyunlar ve programlar bu tuşları kendisi alır.
            Shortcut { sequence: "Pause"; enabled: comp.homeVisible; onActivated: quick.open = !quick.open }
            Shortcut { sequences: ["Print", "SysReq"]; enabled: comp.homeVisible && !quick.open; onActivated: comp.launch({ special: "retro" }) }

            Component.onCompleted: home.forceActiveFocus()
        }
    }

    // xdg-shell: yeni pencere durum çubuğunun altını kaplayacak şekilde büyütülür.
    XdgShell {
        onToplevelCreated: (toplevel, xdgSurface) => {
            toplevel.sendMaximized(Qt.size(appArea.width, appArea.height))
            const client = xdgSurface.surface ? xdgSurface.surface.client : null
            const pid = client ? client.processId : -1
            const key = comp.launchedBy[pid] || toplevel.appId || "?"
            windows.append({ toplevel: toplevel, xdgSurface: xdgSurface,
                             appKey: key, title: toplevel.title || toplevel.appId || key })
            const idx = windows.count - 1
            toplevel.titleChanged.connect(() => {
                for (let i = 0; i < windows.count; ++i)
                    if (windows.get(i).toplevel === toplevel) windows.setProperty(i, "title", toplevel.title)
            })
            comp.showWindow(idx)
        }
    }

    // İstemcilere pencere çerçevesini kabuğun çizdiğini söyler (çerçevesiz pencere).
    XdgDecorationManagerV1 { preferredMode: XdgToplevel.ServerSideDecoration }
}
