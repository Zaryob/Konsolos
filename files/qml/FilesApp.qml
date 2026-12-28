import QtQuick
import QtQuick.Layouts
import Konsolos.Files
import Konsolos.Common

// Root of Konsolos.Files; the shell calls openMenu/prevSection/nextSection/back.
FocusScope {
    id: root

    property bool active: false
    property bool leftFocused: false
    property int leftIndex: 0
    property bool renaming: false
    property string renameText: ""
    property int renameIndex: -1
    property var selectedEntry: ({})
    property var previewData: ({})
    property string pendingMountObject: ""
    property var trashPaths: []
    property bool trashPermanent: false

    // Opens a terminal in the given folder ("cd" is a shell command and cannot run as a process).
    signal terminalAtRequested(string directory)
    signal assistantRequested()

    // What Katip looks at when it is opened here: the selected item, or the open folder.
    readonly property var assistantTopic: {
        const path = root.selectedEntry.path ? String(root.selectedEntry.path) : dirModel.path
        return { "kind": "files", "subject": path, "screen": "Files screen", "example": qsTr("ör. neden açamıyorum?"),
                 "title": path === "/" ? path : path.slice(path.lastIndexOf("/") + 1) }
    }

    readonly property color appColor: Theme.appColor("files")
    readonly property color appTint: Theme.appTint("files")
    readonly property int listRowHeight: 40
    readonly property int sidebarWidth: 138
    readonly property int previewWidth: 196
    readonly property int sizeColumnWidth: 64
    readonly property int timeColumnWidth: 48

    readonly property int placeCount: places.places.length
    readonly property int driveCount: drives.drives.length
    readonly property int netCount: netMounts.count
    // The last row on the left adds a shared folder of Windows.
    readonly property int addIndex: netMounts.windowsAvailable ? placeCount + driveCount + netCount : -1
    readonly property int leftCount: placeCount + driveCount + netCount + (addIndex >= 0 ? 1 : 0)
    readonly property var leftServer: {
        const index = root.leftIndex - root.placeCount - root.driveCount
        return root.leftFocused && index >= 0 && index < root.netCount ? netMounts.servers[index] : null
    }
    readonly property bool markingActive: dirModel.markedCount > 0

    // ".." is the way up, not something to move or delete.
    readonly property bool onParent: !!root.selectedEntry && root.selectedEntry.name === ".."
    readonly property int targetCount: dirModel.markedCount > 0 ? dirModel.markedCount
        : (list.currentIndex >= 0 && dirModel.count > 0 && !root.onParent ? 1 : 0)
    readonly property string targetSizeText: dirModel.markedCount > 0
        ? root.formatBytes(dirModel.markedSize)
        : (root.selectedEntry && root.selectedEntry.sizeText ? String(root.selectedEntry.sizeText) : "0 B")

    readonly property string summaryText: qsTr("%1 dosya · %2  hedef: %3")
        .arg(root.targetCount)
        .arg(root.targetSizeText)
        .arg(root.tildePath(root.currentDir()))

    // For the switch panel and the home tile: "~" at home, otherwise the folder's name.
    readonly property string statusText: {
        const crumbs = dirModel.breadcrumb
        return crumbs && crumbs.length > 0 ? crumbs[crumbs.length - 1] : root.folderName(dirModel.path)
    }

    readonly property var browseHints: [
        { "key": "A", "label": qsTr("Aç") },
        { "key": "X", "label": qsTr("İşaretle") },
        { "key": "Y", "label": qsTr("Terminal") },
        { "key": "◀▶", "label": qsTr("Üst/alt") },
        { "key": "START", "label": qsTr("İşlemler"), "trailing": true },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ]

    readonly property var panelHints: [
        { "key": "✛", "label": qsTr("Eylem") },
        { "key": "A", "label": qsTr("Uygula") },
        { "key": "B", "label": qsTr("Kapat") },
        { "key": "X", "label": qsTr("İşareti kaldır") },
        { "key": "START", "label": qsTr("Kapat"), "trailing": true }
    ]

    readonly property var leftHints: {
        const server = root.leftServer
        const list = [{ "key": "A", "label": server && server.mounted !== true ? qsTr("Bağlan")
                                             : root.leftIndex === root.addIndex ? qsTr("Ekle") : qsTr("Aç") }]
        if (server && server.mounted === true)
            list.push({ "key": "X", "label": qsTr("Bağlantıyı kes") })
        else if (server && server.windows === true)
            list.push({ "key": "X", "label": qsTr("Unut") })
        list.push({ "key": "R", "label": qsTr("Dosyalara") },
                  { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true })
        return list
    }

    readonly property var hints: shareForm.opened ? shareForm.hints : panel.opened ? root.panelHints
                                 : root.leftFocused ? root.leftHints : root.browseHints

    readonly property var opsActions: [
        { "label": qsTr("Kopyala"), "icon": "copy", "hint": "Ctrl+C", "enabled": root.targetCount > 0 },
        { "label": qsTr("Taşı"), "icon": "cut", "hint": "Ctrl+X", "enabled": root.targetCount > 0 },
        { "label": qsTr("Yapıştır"), "icon": "paste", "hint": "Ctrl+V", "enabled": fileOps.clipboardCount > 0 },
        { "label": qsTr("Ad değiştir"), "icon": "rename", "hint": "F2", "enabled": root.targetCount === 1 },
        { "label": qsTr("Sıkıştır"), "icon": "archive", "hint": "", "enabled": root.targetCount > 0 },
        { "label": qsTr("Çöpe at"), "icon": "trash", "hint": "Del", "danger": true, "enabled": root.targetCount > 0 },
        { "label": qsTr("Kâtip'e sor"), "icon": "pen", "hint": "", "enabled": true },
        { "label": dirModel.showHidden ? qsTr("Gizlileri sakla") : qsTr("Gizlileri göster"), "icon": "eye", "hint": ".", "enabled": true }
    ]

    DirModel {
        id: dirModel
    }

    FileOps {
        id: fileOps

        onFinished: (ok, message) => {
            toast.show(message.length > 0 ? message
                                          : (ok ? qsTr("İşlem tamamlandı") : qsTr("İşlem başarısız")),
                       ok ? "ok" : "error")
            if (ok) {
                dirModel.refresh()
                root.updateSelection()
            }
        }
    }

    Drives {
        id: drives
    }

    NetMounts {
        id: netMounts
    }

    Places {
        id: places
    }

    FilePreview {
        id: previewer
    }

    onActiveChanged: {
        if (root.active) {
            drives.refresh()
            netMounts.refresh()
            dirModel.refresh()
            root.forceActiveFocus()
            root.updateSelection()
        } else {
            root.renaming = false
            panel.opened = false
        }
    }

    onLeftCountChanged: {
        if (root.leftIndex >= root.leftCount)
            root.leftIndex = Math.max(0, root.leftCount - 1)
    }

    Component.onCompleted: {
        if (dirModel.path.length === 0)
            dirModel.path = places.home.length > 0 ? places.home : "/"
        dirModel.refresh()
        if (root.active)
            drives.refresh()
        root.updateSelection()
    }

    Connections {
        target: dirModel
        ignoreUnknownSignals: true

        function onPathChanged() {
            root.handlePathChanged()
        }
        function onCountChanged() {
            if (dirModel.count === 0)
                list.currentIndex = -1
            else if (list.currentIndex < 0 || list.currentIndex >= dirModel.count)
                list.currentIndex = 0
            root.updateSelection()
        }
        function onModelReset() {
            root.updateSelection()
        }
        function onDataChanged() {
            root.updateSelection()
        }
        function onLoadingChanged() {
            root.updateSelection()
        }
    }

    Connections {
        target: drives
        ignoreUnknownSignals: true

        function onMountFinished(objectPath, ok, mountPoint, message) {
            if (objectPath !== root.pendingMountObject)
                return
            root.pendingMountObject = ""
            if (ok && mountPoint.length > 0)
                root.openPath(mountPoint)
            else
                toast.show(message.length > 0 ? message : qsTr("Sürücü bağlanamadı"), "error")
        }
        function onUnmountFinished(objectPath, ok, message) {
            if (!ok)
                toast.show(message.length > 0 ? message : qsTr("Sürücü ayrılamadı"), "error")
        }
        function onEjectFinished(objectPath, ok, message) {
            toast.show(ok ? qsTr("Sürücü çıkarıldı")
                          : (message.length > 0 ? message : qsTr("Çıkarılamadı")),
                       ok ? "ok" : "error")
            if (ok)
                drives.refresh()
        }
    }

    Connections {
        target: netMounts
        ignoreUnknownSignals: true

        function onMountFinished(alias, ok, mountPoint, message) {
            if (ok && mountPoint.length > 0) {
                root.openPath(mountPoint)
                return
            }
            toast.show(message.length > 0 ? message : qsTr("Sunucu bağlanamadı"), "error")
            dirModel.refresh()
        }

        function onShareAdded(ok, alias, message) {
            if (!ok) {
                if (shareForm.opened)
                    shareForm.refused(message)
                else
                    toast.show(message, "error")
                return
            }
            shareForm.close()
            netMounts.mount(alias)
        }

        function onUnmountFinished(alias, ok, message) {
            toast.show(ok ? qsTr("%1 ayrıldı").arg(alias)
                          : (message.length > 0 ? message : qsTr("Bağlantı kesilemedi")),
                       ok ? "ok" : "error")
            dirModel.refresh()
        }
    }

    function currentDir() {
        return dirModel.path.length > 0 ? dirModel.path : places.home
    }

    function folderName(path) {
        if (!path || path.length === 0 || path === "/")
            return "/"
        var parts = String(path).split("/")
        for (var i = parts.length - 1; i >= 0; --i) {
            if (parts[i].length > 0)
                return parts[i]
        }
        return "/"
    }

    function tildePath(path) {
        if (!path)
            return ""
        var text = String(path)
        var home = places.home !== undefined ? String(places.home) : ""
        if (home.length > 1) {
            if (text === home)
                return "~"
            if (text.indexOf(home + "/") === 0)
                return "~" + text.substring(home.length)
        }
        return text
    }

    function formatBytes(bytes) {
        var value = Number(bytes)
        if (!isFinite(value) || value <= 0)
            return "0 B"
        var units = ["B", "KB", "MB", "GB", "TB"]
        var index = 0
        while (value >= 1024 && index < units.length - 1) {
            value /= 1024
            ++index
        }
        var text = index === 0 ? String(Math.round(value)) : value.toFixed(value < 10 ? 1 : 0)
        return text.replace(".", ",") + " " + units[index]
    }

    function escapeHtml(text) {
        return String(text)
            .replace(/&/g, "&amp;")
            .replace(/</g, "&lt;")
            .replace(/>/g, "&gt;")
    }

    function breadcrumbHtml(parts) {
        if (!parts || parts.length === 0)
            return ""
        var out = []
        for (var i = 0; i < parts.length; ++i) {
            var part = root.escapeHtml(parts[i])
            if (i === parts.length - 1)
                out.push("<b>" + part + "</b>")
            else
                out.push(part)
        }
        return out.join(' <span style="color:#8B98A5">/</span> ')
    }

    function isUnderPath(path, base) {
        var text = path ? String(path) : ""
        var root_ = base ? String(base) : ""
        if (text.length === 0 || root_.length === 0)
            return false
        if (text === root_)
            return true
        return text.indexOf(root_ + "/") === 0
    }

    function sortMark(key) {
        return dirModel.sortKey === key ? " ▾" : ""
    }

    function setSort(key) {
        if (dirModel.sortKey === key)
            return
        dirModel.sortKey = key
        dirModel.refresh()
        list.currentIndex = dirModel.count > 0 ? 0 : -1
        root.updateSelection()
    }

    function gitLetter(status) {
        if (status === undefined || status === null)
            return ""
        var text = String(status).trim()
        if (text.length === 0)
            return ""
        if (text === "??")
            return "?"
        var last = text.charAt(text.length - 1)
        if (last === "M" || last === "A" || last === "D" || last === "R"
                || last === "C" || last === "?" || last === "U")
            return last
        return text.charAt(0)
    }

    function gitColor(status) {
        var letter = root.gitLetter(status)
        if (letter === "M")
            return Theme.accent
        if (letter === "A" || letter === "?")
            return Theme.ok
        if (letter === "D")
            return Theme.danger
        return Theme.muted
    }

    function gitText(status) {
        if (status === undefined || status === null || String(status).length === 0)
            return "—"
        var letter = root.gitLetter(status)
        if (letter === "M")
            return qsTr("değişti (M)")
        if (letter === "A" || letter === "?")
            return qsTr("yeni")
        if (letter === "D")
            return qsTr("silindi (D)")
        return String(status)
    }

    function currentEntry() {
        if (list.currentIndex < 0 || list.currentIndex >= dirModel.count)
            return ({})
        return dirModel.entry(list.currentIndex)
    }

    function targetPaths() {
        if (dirModel.markedCount > 0)
            return dirModel.markedPaths()
        var entry = root.currentEntry()
        return entry && entry.path && entry.name !== ".." ? [String(entry.path)] : []
    }

    function updateSelection() {
        if (dirModel.count === 0 || list.currentIndex < 0 || list.currentIndex >= dirModel.count) {
            root.selectedEntry = ({})
            root.previewData = ({})
            return
        }
        var entry = dirModel.entry(list.currentIndex)
        root.selectedEntry = entry
        var path = entry && entry.path ? String(entry.path) : ""
        if (path.length === 0 || netMounts.isNetworkPath(path))
            root.previewData = ({})
        else
            root.previewData = previewer.preview(path)
    }

    function previewText() {
        var raw = root.previewData.text !== undefined ? String(root.previewData.text) : ""
        return raw.indexOf("\t") >= 0 ? raw.split("\t").join("    ") : raw
    }

    function previewSource() {
        if (root.previewData.kind !== "image")
            return ""
        if (!root.selectedEntry || !root.selectedEntry.path)
            return ""
        return "file://" + String(root.selectedEntry.path)
    }

    function handlePathChanged() {
        root.renaming = false
        dirModel.clearMarks()
        list.currentIndex = dirModel.count > 0 ? 0 : -1
        root.updateSelection()
    }

    function openPath(path) {
        if (!path || String(path).length === 0)
            return
        root.renaming = false
        root.leftFocused = false
        dirModel.clearMarks()
        dirModel.path = String(path)
        dirModel.refresh()
        list.currentIndex = dirModel.count > 0 ? 0 : -1
        root.updateSelection()
    }

    function openLeftEntry(index) {
        if (index < 0)
            return
        if (index < root.placeCount) {
            var place = places.places[index]
            if (place && place.path)
                root.openPath(String(place.path))
            return
        }

        var driveIndex = index - root.placeCount
        if (driveIndex < root.driveCount) {
            var drive = drives.drives[driveIndex]
            if (!drive)
                return
            var mountPoint = drive.mountPoint !== undefined ? String(drive.mountPoint) : ""
            if (mountPoint.length > 0) {
                root.openPath(mountPoint)
                return
            }
            root.pendingMountObject = drive.objectPath !== undefined ? String(drive.objectPath) : ""
            if (root.pendingMountObject.length > 0)
                drives.mount(root.pendingMountObject)
            return
        }

        if (index === root.addIndex) {
            shareForm.open()
            return
        }

        var netIndex = index - root.placeCount - root.driveCount
        if (netIndex < 0 || netIndex >= root.netCount)
            return
        var server = netMounts.servers[netIndex]
        if (!server)
            return

        var point = server.mountPoint !== undefined ? String(server.mountPoint) : ""
        if (server.mounted === true && point.length > 0) {
            root.openPath(point)
            return
        }
        if (server.busy === true)
            return
        if (server.canMount !== true) {
            toast.show(qsTr("Bu sunucu adı bağlanamaz"), "error")
            return
        }
        netMounts.mount(String(server.alias))
    }

    function unmountNet(alias, mountPoint) {
        if (!alias || String(alias).length === 0)
            return
        if (root.isUnderPath(root.currentDir(), mountPoint))
            root.openPath(netMounts.rootPath)
        netMounts.unmount(String(alias))
    }

    function unmountFocusedServer() {
        var index = root.leftIndex - root.placeCount - root.driveCount
        if (index < 0 || index >= root.netCount)
            return false
        var server = netMounts.servers[index]
        if (server && server.mounted !== true && server.windows === true) {
            forgetSheet.alias = String(server.alias)
            forgetSheet.open()
            return true
        }
        if (!server || server.mounted !== true)
            return false
        root.unmountNet(String(server.alias), String(server.mountPoint))
        return true
    }

    function moveLeft(delta) {
        if (root.leftCount === 0)
            return
        root.leftFocused = true
        var next = root.leftIndex + delta
        if (next < 0)
            next = root.leftCount - 1
        if (next >= root.leftCount)
            next = 0
        root.leftIndex = next
        root.forceActiveFocus()
    }

    function moveList(delta) {
        if (dirModel.count === 0)
            return
        var next = list.currentIndex + delta
        if (next < 0)
            next = 0
        if (next >= dirModel.count)
            next = dirModel.count - 1
        list.currentIndex = next
        list.positionViewAtIndex(next, ListView.Contain)
        root.updateSelection()
    }

    function activateCurrent() {
        if (root.leftFocused) {
            root.openLeftEntry(root.leftIndex)
            return
        }
        if (dirModel.count === 0 || list.currentIndex < 0)
            return
        var entry = root.currentEntry()
        if (!entry || !entry.path)
            return
        if (entry.isDir)
            root.openPath(String(entry.path))
        else if (root.isPicture(entry.name))
            root.openPicture(String(entry.path))
        else
            root.updateSelection()
    }

    function toggleMarkAndDown() {
        if (root.leftFocused || dirModel.count === 0 || list.currentIndex < 0)
            return
        var index = list.currentIndex
        dirModel.toggleMark(index)
        if (index + 1 < dirModel.count) {
            list.currentIndex = index + 1
            list.positionViewAtIndex(index + 1, ListView.Contain)
        }
        root.updateSelection()
    }

    function copySelection(cut) {
        var paths = root.targetPaths()
        if (paths.length === 0) {
            toast.show(qsTr("Öğe seçilmedi"), "error")
            return
        }
        fileOps.setClipboard(paths, cut)
        toast.show(cut ? qsTr("%1 öğe taşınacak").arg(paths.length)
                       : qsTr("%1 öğe kopyalandı").arg(paths.length), "ok")
    }

    function pasteSelection() {
        if (fileOps.clipboardCount === 0) {
            toast.show(qsTr("Pano boş"), "error")
            return
        }
        fileOps.paste(root.currentDir())
    }

    function compressSelection() {
        var paths = root.targetPaths()
        if (paths.length === 0)
            return
        var base = String(paths[0]).split("/").pop()
        if (!base || base.length === 0)
            base = "arsiv"
        var archive = root.currentDir() + "/" + base + ".tar.gz"
        fileOps.compress(paths, archive)
        toast.show(qsTr("Sıkıştırılıyor: %1").arg(base + ".tar.gz"), "info")
    }

    function beginRename() {
        if (root.targetPaths().length !== 1) {
            toast.show(qsTr("Tek öğe seçin"), "error")
            return
        }
        var entry = root.currentEntry()
        if (!entry || !entry.path)
            return
        panel.opened = false
        root.renaming = true
        root.renameText = String(entry.name)
        root.renameIndex = list.currentIndex
        Qt.callLater(function() {
            renameField.input.forceActiveFocus()
            renameField.input.selectAll()
        })
    }

    function commitRename() {
        if (!root.renaming)
            return
        var entry = root.renameIndex >= 0 ? dirModel.entry(root.renameIndex) : root.currentEntry()
        var name = root.renameText.trim()
        root.renaming = false
        if (!entry || !entry.path)
            return
        if (name.length === 0 || name === entry.name) {
            root.forceActiveFocus()
            return
        }
        var ok = fileOps.rename(String(entry.path), name)
        if (ok) {
            dirModel.refresh()
            toast.show(qsTr("Yeniden adlandırıldı"), "ok")
        } else {
            toast.show(qsTr("Ad değiştirilemedi"), "error")
        }
        root.forceActiveFocus()
    }

    function cancelRename() {
        root.renaming = false
        root.forceActiveFocus()
        root.updateSelection()
    }

    function hasNetworkTargets(paths) {
        for (var i = 0; i < paths.length; ++i) {
            if (netMounts.isNetworkPath(String(paths[i])))
                return true
        }
        return false
    }

    function confirmTrash() {
        var paths = root.targetPaths()
        if (paths.length === 0)
            return
        root.trashPaths = paths
        root.trashPermanent = root.hasNetworkTargets(paths)
        if (root.trashPermanent) {
            trashSheet.title = qsTr("Kalıcı olarak sil")
            trashSheet.subtitle = qsTr("Ağ klasöründe çöp kutusu yok. Kalıcı olarak silinsin mi?")
            trashSheet.model = [
                { "label": qsTr("Vazgeç"), "icon": "" },
                { "label": qsTr("Kalıcı olarak sil"), "icon": "trash", "danger": true }
            ]
        } else {
            trashSheet.title = qsTr("Çöpe at")
            trashSheet.subtitle = qsTr("%1 öğe").arg(paths.length)
            trashSheet.model = [
                { "label": qsTr("Çöpe at"), "icon": "trash", "danger": true },
                { "label": qsTr("Vazgeç"), "icon": "" }
            ]
        }
        trashSheet.open()
    }

    function runTrash(index) {
        var paths = root.trashPaths
        var permanent = root.trashPermanent
        trashSheet.close()
        root.trashPaths = []
        root.trashPermanent = false
        if (paths.length === 0)
            return
        if (permanent) {
            if (index !== 1)
                return
            fileOps.removePermanently(paths)
            return
        }
        if (index !== 0)
            return
        fileOps.trash(paths)
    }

    // Y and the button do the same: a terminal in the current folder.
    function openTerminalHere() {
        root.terminalAtRequested(root.currentDir())
    }

    function runAction(index) {
        var action = root.opsActions[index]
        if (!action || action.enabled === false)
            return
        if (index === 0)
            root.copySelection(false)
        else if (index === 1)
            root.copySelection(true)
        else if (index === 2)
            root.pasteSelection()
        else if (index === 3)
            root.beginRename()
        else if (index === 4)
            root.compressSelection()
        else if (index === 5)
            root.confirmTrash()
        else if (index === 6) {
            panel.opened = false
            root.assistantRequested()
        } else if (index === 7) {
            dirModel.showHidden = !dirModel.showHidden
            panel.opened = false
        }
    }

    // The pictures of the folder, in the order of the list.
    function openPicture(path) {
        const pictures = []
        for (let i = 0; i < dirModel.count; ++i) {
            const entry = dirModel.entry(i)
            if (entry.isDir !== true && root.isPicture(entry.name))
                pictures.push(String(entry.path))
        }
        viewer.open(pictures, path)
    }

    function isPicture(name) {
        return /\.(png|jpe?g|gif|bmp|webp|svg)$/i.test(String(name))
    }

    function setSection(left) {
        root.leftFocused = left
        if (left && root.leftIndex >= root.leftCount)
            root.leftIndex = Math.max(0, root.leftCount - 1)
        root.forceActiveFocus()
        if (!left)
            root.updateSelection()
    }

    function prevSection() {
        root.setSection(true)
    }

    function nextSection() {
        root.setSection(false)
    }

    function back() {
        if (shareForm.back())
            return true
        if (forgetSheet.opened) {
            forgetSheet.close()
            return true
        }
        if (viewer.visible) {
            viewer.close()
            return true
        }
        if (trashSheet.opened) {
            trashSheet.close()
            return true
        }
        if (panel.opened) {
            panel.opened = false
            root.forceActiveFocus()
            return true
        }
        if (root.renaming) {
            root.cancelRename()
            return true
        }
        return false
    }

    function goUp() {
        if (dirModel.path.length === 0 || dirModel.path === "/")
            return
        const left = root.folderName(dirModel.path)
        dirModel.cdUp()
        // Stay on the folder just left, so ▶ goes back in.
        const row = dirModel.indexOfName(left)
        if (row >= 0) {
            list.currentIndex = row
            list.positionViewAtIndex(row, ListView.Contain)
            root.updateSelection()
        }
    }

    function openMenu() {
        if (viewer.visible || shareForm.opened || forgetSheet.opened)
            return
        if (trashSheet.opened) {
            trashSheet.close()
            return
        }
        if (panel.opened) {
            panel.opened = false
            root.forceActiveFocus()
            return
        }
        panel.opened = true
        panel.forceActiveFocus()
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Up) {
            if (root.leftFocused)
                root.moveLeft(-1)
            else
                root.moveList(-1)
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Down) {
            if (root.leftFocused)
                root.moveLeft(1)
            else
                root.moveList(1)
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            root.activateCurrent()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Left) {
            if (!root.leftFocused)
                root.goUp()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Right) {
            if (root.leftFocused)
                root.nextSection()
            else if (root.currentEntry() && root.currentEntry().isDir && root.currentEntry().name !== "..")
                root.activateCurrent()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Backspace) {
            root.goUp()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_X) {
            if (root.leftFocused && root.unmountFocusedServer()) {
                event.accepted = true
                return
            }
            root.toggleMarkAndDown()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Y) {
            root.openTerminalHere()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_L) {
            root.prevSection()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_R) {
            root.nextSection()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Period) {
            dirModel.showHidden = !dirModel.showHidden
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_F2) {
            root.beginRename()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Delete) {
            root.confirmTrash()
            event.accepted = true
            return
        }
        if (event.modifiers & Qt.ControlModifier) {
            if (event.key === Qt.Key_C) {
                root.copySelection(false)
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_X) {
                root.copySelection(true)
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_V) {
                root.pasteSelection()
                event.accepted = true
                return
            }
        }
    }

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "files"
        title: qsTr("Dosyalar")
        icon: "folder"

        trailing: Row {
            spacing: 8

            Item {
                width: 250
                height: 16
                clip: true

                Text {
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    text: root.breadcrumbHtml(dirModel.breadcrumb)
                    textFormat: Text.RichText
                    elide: Text.ElideLeft
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 12 }
                }
            }

            Rectangle {
                visible: dirModel.markedCount > 0
                height: 18
                width: chipLabel.implicitWidth + 14
                radius: 6
                color: Theme.chipBg

                Text {
                    id: chipLabel
                    anchors.centerIn: parent
                    text: qsTr("%1 seçili").arg(dirModel.markedCount)
                    color: Theme.chipText
                    font { family: Theme.mono; pixelSize: 10 }
                }
            }
        }
    }

    Rectangle {
        id: sidebar
        width: root.sidebarWidth
        anchors { left: parent.left; top: header.bottom; bottom: hintBar.top }
        color: Theme.bg

        Rectangle {
            anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
            width: 1
            color: Theme.divider
        }

        Flickable {
            id: leftFlick
            anchors { fill: parent; margins: 6 }
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: leftColumn.implicitHeight

            // The selected row is always in view.
            function showRow(item) {
                if (!item || leftFlick.height <= 0)
                    return
                const top = item.mapToItem(leftColumn, 0, 0).y
                if (root.leftIndex === 0)
                    leftFlick.contentY = 0
                else if (top < leftFlick.contentY)
                    leftFlick.contentY = top
                else if (top + item.height > leftFlick.contentY + leftFlick.height)
                    leftFlick.contentY = top + item.height - leftFlick.height
            }

        Column {
            id: leftColumn
            width: leftFlick.width
            spacing: 2

            Text {
                text: qsTr("YERLER")
                color: Theme.muted
                leftPadding: 6
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.6 }
            }

            Repeater {
                model: places.places

                delegate: Rectangle {
                    id: placeRow
                    required property int index
                    required property var modelData

                    readonly property bool selected: root.leftFocused && root.leftIndex === index
                    onSelectedChanged: if (selected) leftFlick.showRow(placeRow)

                    width: parent.width
                    height: 34
                    radius: 7
                    color: placeRow.selected ? root.appTint : "transparent"
                    border.width: placeRow.selected ? 1 : 0
                    border.color: root.appColor

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        spacing: 7

                        KIcon {
                            name: index === 0 ? "home" : "folder"
                            size: 14
                            color: placeRow.selected ? root.appColor : Theme.muted
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData && modelData.name !== undefined ? String(modelData.name) : ""
                            elide: Text.ElideRight
                            color: placeRow.selected ? Theme.text : Theme.textSoft
                            font { family: Theme.mono; pixelSize: 12; bold: placeRow.selected }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            root.leftFocused = true
                            root.leftIndex = placeRow.index
                            root.forceActiveFocus()
                            root.openLeftEntry(placeRow.index)
                        }
                    }
                }
            }

            Text {
                text: qsTr("SÜRÜCÜLER")
                color: Theme.muted
                leftPadding: 6
                topPadding: 4
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.6 }
            }

            Repeater {
                model: drives.drives

                delegate: Rectangle {
                    id: driveRow
                    required property int index
                    required property var modelData

                    readonly property int leftPosition: root.placeCount + index
                    readonly property bool selected: root.leftFocused && root.leftIndex === leftPosition
                    onSelectedChanged: if (selected) leftFlick.showRow(driveRow)
                    readonly property bool removable: modelData && modelData.removable === true
                    readonly property bool isNew: modelData && modelData.isNew === true
                    readonly property string mountPoint: modelData && modelData.mountPoint !== undefined
                                                         ? String(modelData.mountPoint) : ""
                    readonly property string objectPath: modelData && modelData.objectPath !== undefined
                                                         ? String(modelData.objectPath) : ""
                    readonly property string freeText: modelData && modelData.freeText !== undefined
                                                       ? String(modelData.freeText) : ""

                    width: parent.width
                    height: 34
                    radius: 7
                    color: driveRow.selected ? root.appTint : "transparent"
                    border.width: driveRow.selected ? 1 : 0
                    border.color: root.appColor

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        spacing: 7

                        KIcon {
                            name: driveRow.removable ? "usb" : "server"
                            size: 14
                            color: driveRow.selected ? root.appColor : Theme.muted
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0

                            Text {
                                Layout.fillWidth: true
                                text: modelData && modelData.name !== undefined ? String(modelData.name) : ""
                                elide: Text.ElideRight
                                color: driveRow.selected ? Theme.text : Theme.textSoft
                                font { family: Theme.mono; pixelSize: 12; bold: driveRow.selected }
                            }

                            Text {
                                Layout.fillWidth: true
                                visible: driveRow.freeText.length > 0
                                text: driveRow.freeText
                                elide: Text.ElideRight
                                color: Theme.muted
                                font { family: Theme.mono; pixelSize: 10 }
                            }
                        }

                        Rectangle {
                            visible: driveRow.isNew
                            width: newLabel.implicitWidth + 10
                            height: 16
                            radius: 4
                            color: Theme.chipBg

                            Text {
                                id: newLabel
                                anchors.centerIn: parent
                                text: qsTr("yeni")
                                color: Theme.chipText
                                font { family: Theme.mono; pixelSize: 9 }
                            }
                        }
                    }

                    Text {
                        visible: driveRow.removable && driveRow.mountPoint.length > 0
                        anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                        text: "⏏"
                        color: Theme.muted
                        z: 3
                        font { family: Theme.mono; pixelSize: 13 }

                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -6
                            onClicked: {
                                if (driveRow.objectPath.length > 0)
                                    drives.eject(driveRow.objectPath)
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            root.leftFocused = true
                            root.leftIndex = driveRow.leftPosition
                            root.forceActiveFocus()
                            root.openLeftEntry(driveRow.leftPosition)
                        }
                    }
                }
            }

            Text {
                text: qsTr("AĞ")
                color: Theme.muted
                leftPadding: 6
                topPadding: 4
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.6 }
            }

            Text {
                visible: !netMounts.available
                text: qsTr("sshfs kurulu değil")
                color: Theme.muted
                leftPadding: 6
                width: parent.width - 12
                wrapMode: Text.WordWrap
                font { family: Theme.mono; pixelSize: 11 }
            }

            Text {
                visible: netMounts.available && netMounts.count === 0 && !netMounts.windowsAvailable
                text: qsTr("SSH'da kayıtlı sunucu yok")
                color: Theme.muted
                leftPadding: 6
                width: parent.width - 12
                wrapMode: Text.WordWrap
                font { family: Theme.mono; pixelSize: 11 }
            }

            Repeater {
                model: netMounts.servers

                delegate: Rectangle {
                    id: netRow
                    required property int index
                    required property var modelData

                    readonly property int leftPosition: root.placeCount + root.driveCount + index
                    readonly property bool selected: root.leftFocused && root.leftIndex === leftPosition
                    onSelectedChanged: if (selected) leftFlick.showRow(netRow)
                    readonly property string alias: modelData && modelData.alias !== undefined
                                                   ? String(modelData.alias) : ""
                    readonly property string address: modelData && modelData.address !== undefined
                                                     ? String(modelData.address) : ""
                    readonly property string mountPoint: modelData && modelData.mountPoint !== undefined
                                                        ? String(modelData.mountPoint) : ""
                    readonly property bool mounted: modelData && modelData.mounted === true
                    readonly property bool busy: modelData && modelData.busy === true
                    readonly property bool canMount: modelData && modelData.canMount === true

                    width: parent.width
                    height: 34
                    radius: 7
                    color: netRow.selected ? root.appTint : "transparent"
                    border.width: netRow.selected ? 1 : 0
                    border.color: root.appColor

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 24
                        spacing: 7

                        KIcon {
                            name: netRow.modelData && netRow.modelData.windows === true ? "computer" : "server"
                            size: 14
                            color: netRow.selected ? root.appColor : Theme.muted
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0

                            Text {
                                Layout.fillWidth: true
                                text: netRow.alias
                                elide: Text.ElideRight
                                color: netRow.selected ? Theme.text : Theme.textSoft
                                font { family: Theme.mono; pixelSize: 12; bold: netRow.selected }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: netRow.busy ? qsTr("işleniyor")
                                                  : (netRow.mounted ? qsTr("bağlı") : netRow.address)
                                elide: Text.ElideRight
                                color: Theme.muted
                                font { family: Theme.mono; pixelSize: 10 }
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            root.leftFocused = true
                            root.leftIndex = netRow.leftPosition
                            root.forceActiveFocus()
                            root.openLeftEntry(netRow.leftPosition)
                        }
                    }

                    Text {
                        visible: netRow.mounted && !netRow.busy
                        anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                        text: "⏏"
                        color: Theme.muted
                        z: 3
                        font { family: Theme.mono; pixelSize: 13 }

                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -6
                            onClicked: root.unmountNet(netRow.alias, netRow.mountPoint)
                        }
                    }
                }
            }

            Rectangle {
                id: addRow
                readonly property bool selected: root.leftFocused && root.leftIndex === root.addIndex
                onSelectedChanged: if (selected) leftFlick.showRow(addRow)

                visible: root.addIndex >= 0
                width: parent.width
                height: 34
                radius: 7
                color: addRow.selected ? root.appTint : "transparent"
                border.width: addRow.selected ? 1 : 0
                border.color: root.appColor

                Text {
                    anchors { left: parent.left; leftMargin: 8; right: parent.right; rightMargin: 6
                              verticalCenter: parent.verticalCenter }
                    text: qsTr("+ Windows ekle")
                    elide: Text.ElideRight
                    color: addRow.selected ? Theme.text : Theme.muted
                    font { family: Theme.mono; pixelSize: 12; bold: addRow.selected }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        root.leftFocused = true
                        root.leftIndex = root.addIndex
                        root.forceActiveFocus()
                        root.openLeftEntry(root.addIndex)
                    }
                }
            }
        }
        }
    }

    Item {
        id: middle
        anchors { left: sidebar.right; right: previewPane.left; top: header.bottom; bottom: hintBar.top }

        Rectangle {
            id: listHeader
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: 22
            color: Theme.bg

            RowLayout {
                anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                spacing: 6

                Rectangle {
                    visible: root.markingActive
                    Layout.preferredWidth: 16
                    Layout.preferredHeight: 16
                    color: "transparent"
                }

                Item {
                    Layout.preferredWidth: 16
                    Layout.preferredHeight: 1
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("AD") + root.sortMark("name")
                    color: dirModel.sortKey === "name" ? root.appColor : Theme.muted
                    font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.setSort("name")
                    }
                }

                Text {
                    Layout.preferredWidth: root.sizeColumnWidth
                    horizontalAlignment: Text.AlignRight
                    text: qsTr("BOYUT") + root.sortMark("size")
                    color: dirModel.sortKey === "size" ? root.appColor : Theme.muted
                    font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.setSort("size")
                    }
                }

                Text {
                    Layout.preferredWidth: root.timeColumnWidth
                    horizontalAlignment: Text.AlignRight
                    text: qsTr("DEĞİŞTİ") + root.sortMark("modified")
                    color: dirModel.sortKey === "modified" ? root.appColor : Theme.muted
                    font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.setSort("modified")
                    }
                }
            }
        }

        ListView {
            id: list
            anchors { left: parent.left; right: parent.right; top: listHeader.bottom; bottom: parent.bottom; margins: 6 }
            clip: true
            model: dirModel
            keyNavigationEnabled: true
            currentIndex: 0
            onCurrentIndexChanged: root.updateSelection()

            delegate: Rectangle {
                id: row
                required property int index
                required property var model

                readonly property bool current: ListView.isCurrentItem
                readonly property bool marked: model.marked === true
                readonly property bool isDir: model.isDir === true
                readonly property string gitStatusText: model.gitStatus !== undefined ? String(model.gitStatus) : ""
                readonly property string gitLetterText: root.gitLetter(gitStatusText)
                // Cut, and gone from here after the paste.
                readonly property bool cut: fileOps.clipboardCut && fileOps.cutPaths.includes(String(model.path))

                width: list.width
                height: root.listRowHeight
                radius: 8
                color: row.current ? root.appTint : "transparent"
                border.width: row.current ? 2 : 0
                border.color: root.appColor

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 6
                    opacity: row.cut ? 0.4 : 1

                    Rectangle {
                        visible: root.markingActive
                        Layout.preferredWidth: 16
                        Layout.preferredHeight: 16
                        radius: 4
                        color: row.marked ? root.appColor : "transparent"
                        border.width: 1.5
                        border.color: row.marked ? root.appColor : Theme.border

                        Text {
                            anchors.centerIn: parent
                            visible: row.marked
                            text: "✓"
                            color: Theme.bg
                            font { family: Theme.mono; pixelSize: 11; bold: true }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                dirModel.toggleMark(row.index)
                                root.updateSelection()
                            }
                        }
                    }

                    KIcon {
                        name: row.isDir ? "folder" : "file"
                        size: 16
                        color: row.current ? Theme.accent : (row.isDir ? root.appColor : Theme.muted)
                    }

                    Text {
                        Layout.fillWidth: true
                        text: model.name !== undefined ? String(model.name) : ""
                        elide: Text.ElideRight
                        color: Theme.text
                        font { family: Theme.mono; pixelSize: 13 }
                    }

                    Text {
                        visible: row.gitLetterText.length > 0
                        text: row.gitLetterText
                        color: root.gitColor(row.gitStatusText)
                        font { family: Theme.mono; pixelSize: 11; bold: true }
                    }

                    Text {
                        Layout.preferredWidth: root.sizeColumnWidth
                        horizontalAlignment: Text.AlignRight
                        text: model.sizeText !== undefined ? String(model.sizeText) : ""
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }

                    Text {
                        Layout.preferredWidth: root.timeColumnWidth
                        horizontalAlignment: Text.AlignRight
                        text: model.modifiedText !== undefined ? String(model.modifiedText) : ""
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        root.leftFocused = false
                        list.currentIndex = row.index
                        root.forceActiveFocus()
                        root.updateSelection()
                    }
                }
            }
        }

        Text {
            anchors.centerIn: list
            visible: dirModel.loading
            z: 6
            text: qsTr("Yükleniyor…")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 12 }
        }

        KField {
            id: renameField
            z: 10
            visible: root.renaming
            kind: "files"
            label: qsTr("Yeni ad")
            text: root.renameText
            anchors { left: list.left; right: list.right; top: list.top }
            anchors.topMargin: Math.max(0, root.renameIndex * root.listRowHeight - list.contentY)

            onEdited: (value) => root.renameText = value
            onAccepted: root.commitRename()
        }
    }

    Rectangle {
        id: previewPane
        width: root.previewWidth
        anchors { right: parent.right; top: header.bottom; bottom: hintBar.top }
        color: Theme.bar

        Rectangle {
            anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
            width: 1
            color: Theme.divider
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 6

            Text {
                Layout.fillWidth: true
                text: root.selectedEntry && root.selectedEntry.name !== undefined
                      ? String(root.selectedEntry.name) : ""
                color: Theme.text
                elide: Text.ElideRight
                font { family: Theme.mono; pixelSize: 13; bold: true }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 70
                visible: root.previewData.kind === "text"
                radius: 7
                color: Theme.bg
                border.width: 1
                border.color: Theme.border

                Text {
                    anchors.fill: parent
                    anchors.margins: 6
                    text: root.previewText()
                    color: Theme.textSoft
                    wrapMode: Text.NoWrap
                    clip: true
                    maximumLineCount: 25
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }

            Image {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 70
                visible: root.previewData.kind === "image"
                source: root.previewSource()
                asynchronous: true
                autoTransform: true
                sourceSize.width: 200
                sourceSize.height: 180
                fillMode: Image.PreserveAspectFit
            }

            Text {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: root.previewData.kind !== "text" && root.previewData.kind !== "image"
                text: root.previewData.mimeComment !== undefined ? String(root.previewData.mimeComment) : ""
                color: Theme.muted
                wrapMode: Text.Wrap
                verticalAlignment: Text.AlignTop
                font { family: Theme.mono; pixelSize: 11 }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 6
                rowSpacing: 3

                Text {
                    text: qsTr("Boyut")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
                Text {
                    Layout.fillWidth: true
                    text: root.selectedEntry && root.selectedEntry.sizeText
                          ? String(root.selectedEntry.sizeText) : "—"
                    color: Theme.textSoft
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11 }
                }

                Text {
                    text: qsTr("İzin")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
                Text {
                    Layout.fillWidth: true
                    text: {
                        var permissions = root.selectedEntry && root.selectedEntry.permissions
                                          ? String(root.selectedEntry.permissions) : "—"
                        var owner = root.selectedEntry && root.selectedEntry.owner
                                    ? String(root.selectedEntry.owner) : ""
                        return owner.length > 0 ? permissions + " · " + owner : permissions
                    }
                    color: Theme.textSoft
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11 }
                }

                Text {
                    text: qsTr("Git")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
                Text {
                    Layout.fillWidth: true
                    text: root.gitText(root.selectedEntry ? root.selectedEntry.gitStatus : "")
                    color: root.gitColor(root.selectedEntry ? root.selectedEntry.gitStatus : "")
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 34
                radius: 7
                color: root.appTint
                border.width: 1
                border.color: root.appColor
                opacity: root.selectedEntry && root.selectedEntry.path ? 1 : 0.45

                Text {
                    anchors.centerIn: parent
                    text: qsTr("Terminali burada aç")
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 12; bold: true }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        if (root.selectedEntry && root.selectedEntry.path)
                            root.openTerminalHere()
                    }
                }
            }
        }
    }

    FilesOpsPanel {
        id: panel
        z: 5
        anchors { left: middle.left; right: middle.right; bottom: middle.bottom }
        summary: root.summaryText
        jobText: fileOps.jobText
        speedText: fileOps.speedText
        progress: fileOps.progress
        busy: fileOps.busy
        actions: root.opsActions
        onActionTriggered: (index) => root.runAction(index)
        onCloseRequested: {
            panel.opened = false
            root.forceActiveFocus()
        }
        onOpenedChanged: {
            if (!panel.opened)
                root.forceActiveFocus()
        }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
        exits: !root.renaming && !shareForm.opened
    }

    KToast {
        id: toast
        z: 10
        anchors { horizontalCenter: parent.horizontalCenter; bottom: hintBar.top; bottomMargin: 8 }
    }

    KActionSheet {
        id: trashSheet
        z: 20
        anchors.fill: parent
        kind: "files"
        title: qsTr("Çöpe at")
        onTriggered: (index) => root.runTrash(index)
        onClosed: root.forceActiveFocus()
    }

    KActionSheet {
        id: forgetSheet
        property string alias
        z: 20
        anchors.fill: parent
        kind: "files"
        title: qsTr("%1 unutulsun mu?").arg(forgetSheet.alias)
        subtitle: qsTr("Dosyalara dokunulmaz; adres ve parola silinir")
        model: [{ "label": qsTr("Unut"), "icon": "" }, { "label": qsTr("Vazgeç"), "icon": "" }]
        onTriggered: (index) => {
            forgetSheet.close()
            if (index === 0)
                netMounts.removeShare(forgetSheet.alias)
        }
        onClosed: root.forceActiveFocus()
    }

    ShareForm {
        id: shareForm
        z: 25
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        busy: netMounts.adding
        onSubmitted: (address, user, password) => netMounts.addShare(address, user, password)
        onClosed: root.forceActiveFocus()
    }

    ImageViewer {
        id: viewer
        z: 30
        anchors.fill: parent
        // The list goes to the picture that was looked at last.
        onClosed: (path) => {
            const row = dirModel.indexOfName(path.split("/").pop())
            if (row >= 0) {
                list.currentIndex = row
                list.positionViewAtIndex(row, ListView.Contain)
            }
            root.forceActiveFocus()
        }
    }
}
