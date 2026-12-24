import QtQuick
import Konsolos.Common
import Konsolos.Media

// Podcasts in two levels: the shows (followed, or found by a search), and the episodes of one.
// Keys: ▲▼, A open or play, X follow a show or download an episode, Y search, B back.
FocusScope {
    id: root

    required property MusicPlayer player
    required property Podcasts podcasts

    signal playRequested(string key)

    readonly property bool inShow: root.podcasts.show.feed !== undefined
    readonly property bool searching: root.podcasts.query.length > 0
    readonly property var rows: root.inShow ? root.podcasts.episodes
                              : root.searching ? root.podcasts.results : root.podcasts.shows
    readonly property var selectedRow: root.rows[list.currentIndex]
    readonly property var selectedState: root.inShow && root.selectedRow
        ? root.podcasts.state(root.selectedRow.key, root.podcasts.revision) : ({})
    readonly property bool selectedBusy: root.inShow && root.selectedRow !== undefined
        && (root.selectedState.waiting === true || root.podcasts.downloading === root.selectedRow.key)

    readonly property var hints: {
        if (sheet.opened)
            return [{ "key": "▲▼", "label": qsTr("Seç") }, { "key": "A", "label": qsTr("Onayla") },
                    { "key": "B", "label": qsTr("Vazgeç") }]
        if (search.typing)
            return [{ "key": "Enter", "label": qsTr("Ara") }, { "key": "▼", "label": qsTr("Liste") },
                    { "key": "L/R", "label": qsTr("Bölüm") }]
        const keys = []
        if (root.selectedRow)
            keys.push({ "key": "A", "label": root.inShow ? qsTr("Çal") : qsTr("Aç") })
        if (root.inShow && !root.podcasts.show.followed)
            keys.push({ "key": "X", "label": qsTr("Abone ol") })
        else if (root.inShow && root.selectedRow)
            keys.push({ "key": "X", "label": root.selectedBusy ? qsTr("İndirmeyi durdur")
                                           : root.selectedState.file ? qsTr("Sil") : qsTr("İndir") })
        else if (!root.inShow && root.selectedRow && root.followed(root.selectedRow.feed))
            keys.push({ "key": "X", "label": qsTr("Aboneliği bırak") })
        if (!root.inShow)
            keys.push({ "key": "Y", "label": qsTr("Ara") })
        if (root.inShow || root.searching)
            keys.push({ "key": "B", "label": qsTr("Geri") })
        keys.push({ "key": "L/R", "label": qsTr("Bölüm") })
        return keys
    }

    // Where the cursor was in the list of shows, and in the episodes.
    property string selectedShow: ""
    property string selectedEpisode: ""

    function followed(feed) { return root.podcasts.shows.some((s) => s.feed === feed) }
    function keyOf(row) { return row === undefined ? "" : root.inShow ? row.key : row.feed }
    function refresh() { root.podcasts.refresh() }
    function restoreFocus() {
        if (sheet.opened) sheet.forceActiveFocus()
        else if (!search.typing) list.forceActiveFocus()
    }
    function back() {
        if (sheet.opened) {
            sheet.close()
            return true
        }
        if (root.inShow) {
            root.podcasts.closeShow()
            list.forceActiveFocus()
            return true
        }
        if (!search.typing && !root.searching && search.text.length === 0)
            return false
        search.text = ""
        root.podcasts.clearSearch()
        list.forceActiveFocus()
        return true
    }
    function select(index) {
        if (index < 0 || index >= list.count)
            return
        list.currentIndex = index
        root.remember()
    }
    function remember() {
        const key = root.keyOf(root.rows[list.currentIndex])
        if (root.inShow) root.selectedEpisode = key
        else root.selectedShow = key
    }
    function activate() {
        const row = root.selectedRow
        if (!row)
            return
        if (root.inShow) root.playRequested(row.key)
        else root.podcasts.openShow(row.feed)
    }
    // X: what the hint bar says.
    function act() {
        const row = root.selectedRow
        if (root.inShow && !root.podcasts.show.followed) {
            root.podcasts.follow(root.podcasts.show.feed)
        } else if (root.inShow && row) {
            if (root.selectedBusy) root.podcasts.cancelDownload(row.key)
            else if (root.selectedState.file) sheet.ask("episode", row.key, row.title, "")
            else root.podcasts.download(row.key)
        } else if (row && root.followed(row.feed)) {
            const files = root.podcasts.downloadCount(row.feed)
            sheet.ask("show", row.feed, row.title,
                      files > 0 ? qsTr("İndirilen %n bölüm de silinir.", "", files) : "")
        }
    }

    function lengthText(seconds) {
        const minutes = Math.max(1, Math.round(seconds / 60))
        return minutes < 60 ? qsTr("%1 dk").arg(minutes)
                            : qsTr("%1 sa %2 dk").arg(Math.floor(minutes / 60)).arg(minutes % 60)
    }
    function episodeText(row, state) {
        const parts = []
        if (row.date && !isNaN(row.date.getTime()))
            parts.push(row.date.toLocaleDateString(Qt.locale(), "d MMM yyyy"))
        const whole = row.seconds > 0 ? row.seconds : state.seconds
        if (state.position > 0 && whole > state.position)
            parts.push(qsTr("%1 kaldı").arg(root.lengthText(whole - state.position)))
        else if (whole > 0)
            parts.push(root.lengthText(whole))
        if (state.done && !(state.position > 0))
            parts.push(qsTr("dinlendi"))
        return parts.join(" · ")
    }

    onVisibleChanged: if (visible) refresh()

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            event.accepted = root.back()
            return
        }
        if (search.typing || sheet.opened)
            return
        switch (event.key) {
        case Qt.Key_Up:
            if (list.currentIndex <= 0 && !root.inShow) search.begin()
            else root.select(list.currentIndex - 1)
            break
        case Qt.Key_Down: root.select(list.currentIndex + 1); break
        case Qt.Key_A:
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.activate()
            break
        case Qt.Key_X: root.act(); break
        case Qt.Key_Y:
        case Qt.Key_Slash:
            if (!root.inShow) search.begin()
            break
        default:
            return
        }
        event.accepted = true
    }

    SearchBox {
        id: search
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8 }
        visible: !root.inShow
        placeholder: qsTr("Podcast ara ya da RSS adresi yaz")
        busy: root.podcasts.loading
        onSubmitted: (words) => {
            root.podcasts.search(words)
            list.forceActiveFocus()
        }
        onLeaveRequested: list.forceActiveFocus()
    }

    // The open show
    Item {
        id: showBar
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8 }
        height: 38
        visible: root.inShow
        Column {
            anchors { left: parent.left; right: followTag.left; leftMargin: 4; rightMargin: 10; verticalCenter: parent.verticalCenter }
            spacing: 2
            Text {
                width: parent.width
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: root.podcasts.show.title || ""
                color: Theme.text
                font { family: Theme.mono; pixelSize: 15; bold: true }
            }
            Text {
                width: parent.width
                visible: text.length > 0
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: root.podcasts.show.author || ""
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }
        Rectangle {
            id: followTag
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            visible: root.inShow && !root.podcasts.show.followed
            width: visible ? followText.implicitWidth + 20 : 0
            height: 28
            radius: 7
            color: Theme.appColor("media")
            Text {
                id: followText
                anchors.centerIn: parent
                text: qsTr("Abone ol")
                color: Theme.ink
                font { family: Theme.mono; pixelSize: 11; bold: true }
            }
            TapHandler { onTapped: root.podcasts.follow(root.podcasts.show.feed) }
        }
    }

    Text {
        anchors.centerIn: list
        visible: list.count === 0
        width: list.width - 60
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: root.podcasts.error.length > 0 ? root.podcasts.error
            : root.podcasts.loading ? qsTr("Aranıyor…")
            : root.searching ? qsTr("“%1” için podcast bulunamadı.").arg(root.podcasts.query)
                             : qsTr("Henüz abone olduğun podcast yok. Y'ye basıp ara.")
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 12 }
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: root.inShow ? showBar.bottom : search.bottom
                  bottom: parent.bottom; margins: 8; topMargin: 4 }
        clip: true
        spacing: 2
        highlightMoveDuration: 120
        boundsBehavior: Flickable.StopAtBounds
        model: root.rows
        // The cursor stays on its show or episode when the list is read again.
        onModelChanged: {
            const wanted = root.inShow ? root.selectedEpisode : root.selectedShow
            const at = root.rows.findIndex((row) => root.keyOf(row) === wanted)
            currentIndex = root.rows.length === 0 ? -1 : Math.max(0, at)
            root.remember()
        }
        delegate: Item {
            id: row
            required property var modelData
            required property int index
            readonly property bool episode: modelData.key !== undefined
            readonly property var now: episode ? root.podcasts.state(modelData.key, root.podcasts.revision) : ({})
            readonly property bool headed: index === 0 && !episode
            width: ListView.view.width
            height: entry.height + (headed ? 22 : 0)

            Text {
                x: 4; y: 4
                visible: row.headed
                text: (root.searching ? qsTr("BULUNANLAR · %1") : qsTr("ABONELİKLER · %1")).arg(root.rows.length)
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
            }
            KListRow {
                id: entry
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                kind: "media"
                rowHeight: 44
                selected: row.ListView.isCurrentItem && !search.typing
                title: row.modelData.title
                subtitle: row.episode ? root.episodeText(row.modelData, row.now) : row.modelData.author
                tag: {
                    if (!row.episode)
                        return row.modelData.fresh > 0 ? qsTr("%1 yeni").arg(row.modelData.fresh)
                             : root.searching && root.followed(row.modelData.feed) ? qsTr("abonesin") : ""
                    if (root.podcasts.downloading === row.modelData.key)
                        return qsTr("iniyor %%1").arg(Math.floor(root.podcasts.downloadProgress * 100))
                    if (root.player.state !== "stop" && root.player.streamId === row.modelData.key)
                        return qsTr("çalıyor")
                    return row.now.waiting ? qsTr("sırada") : row.now.file ? qsTr("indi") : ""
                }
                rightText: row.episode ? "" : qsTr("%n bölüm", "", row.modelData.count)
                onClicked: {
                    root.select(row.index)
                    list.forceActiveFocus()
                    root.activate()
                }
                onPressAndHold: {
                    root.select(row.index)
                    list.forceActiveFocus()
                    root.act()
                }
            }
        }
    }

    // Asks before something is deleted.
    KActionSheet {
        id: sheet
        anchors.fill: parent
        z: 10
        kind: "media"

        property string what: ""
        property string key: ""

        function ask(what, key, title, subtitle) {
            sheet.what = what
            sheet.key = key
            sheet.title = title
            sheet.subtitle = subtitle
            sheet.open()
        }

        model: [
            { "label": sheet.what === "show" ? qsTr("Aboneliği bırak") : qsTr("İndirilen dosyayı sil"), "icon": "trash" },
            { "label": qsTr("Vazgeç"), "icon": "" }
        ]
        onTriggered: (index) => {
            if (index === 0 && sheet.what === "show") root.podcasts.unfollow(sheet.key)
            else if (index === 0) root.podcasts.removeDownload(sheet.key)
            sheet.close()
        }
        onClosed: list.forceActiveFocus()
    }
}
