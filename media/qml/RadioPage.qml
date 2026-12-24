import QtQuick
import Konsolos.Common
import Konsolos.Media

// Internet radio: the favourites with the popular stations of the country below them, or what a
// search found. Keys: ▲▼ station, A play, X favourite, Y search.
FocusScope {
    id: root

    required property MusicPlayer player
    required property RadioBrowser radio

    readonly property bool searching: root.radio.query.length > 0
    // The favourites come first; from this row on they are the popular ones.
    readonly property int favoriteCount: root.searching ? 0 : root.radio.favorites.length
    readonly property var rows: root.searching ? root.radio.results
        : root.radio.favorites.concat(root.radio.popular.filter((s) => !root.radio.favorites.some((f) => f.id === s.id)))

    readonly property var hints: search.typing ? [
        { "key": "Enter", "label": qsTr("Ara") },
        { "key": "▼", "label": qsTr("Liste") },
        { "key": "L/R", "label": qsTr("Bölüm") }
    ] : [
        { "key": "A", "label": qsTr("Çal") },
        { "key": "X", "label": root.selectedIsFavorite ? qsTr("Favoriden çıkar") : qsTr("Favoriye ekle") },
        { "key": "Y", "label": qsTr("Ara") }
    ].concat(root.searching ? [{ "key": "B", "label": qsTr("Geri") }] : [])
     .concat([{ "key": "L/R", "label": qsTr("Bölüm") }])

    property string selectedId: ""
    readonly property bool selectedIsFavorite: root.radio.favorites.some((f) => f.id === root.selectedId)

    function refresh() { if (!root.searching) root.radio.loadPopular() }
    function restoreFocus() {
        if (search.typing) return
        list.forceActiveFocus()
    }
    function back() {
        if (!search.typing && !root.searching && search.text.length === 0)
            return false
        search.text = ""
        root.radio.clearSearch()
        root.radio.loadPopular()
        list.forceActiveFocus()
        return true
    }
    function select(index) {
        if (index < 0 || index >= list.count)
            return
        list.currentIndex = index
        root.selectedId = root.rows[index].id
    }
    function playRow(index) {
        const station = root.rows[index]
        if (station)
            root.player.playStream({ "kind": "radio", "id": station.id, "url": station.url, "title": station.name })
    }
    function toggleFavorite(index) {
        const station = root.rows[index]
        if (station)
            root.radio.toggleFavorite(station)
    }

    onVisibleChanged: if (visible) refresh()

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            event.accepted = root.back()
            return
        }
        if (search.typing)
            return
        switch (event.key) {
        case Qt.Key_Up:
            if (list.currentIndex <= 0) search.begin()
            else root.select(list.currentIndex - 1)
            break
        case Qt.Key_Down: root.select(list.currentIndex + 1); break
        case Qt.Key_A:
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.playRow(list.currentIndex)
            break
        case Qt.Key_X: root.toggleFavorite(list.currentIndex); break
        case Qt.Key_Y:
        case Qt.Key_Slash:
            search.begin()
            break
        default:
            return
        }
        event.accepted = true
    }

    SearchBox {
        id: search
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8 }
        placeholder: qsTr("İstasyon ara")
        busy: root.radio.loading
        onSubmitted: (words) => {
            root.radio.search(words)
            if (words.trim().length === 0) root.radio.loadPopular()
            list.forceActiveFocus()
        }
        onLeaveRequested: list.forceActiveFocus()
    }

    Text {
        anchors.centerIn: list
        visible: list.count === 0
        width: list.width - 60
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: root.radio.error.length > 0 ? root.radio.error
            : root.radio.loading ? qsTr("İstasyonlar alınıyor…")
            : root.searching ? qsTr("“%1” adında istasyon bulunamadı.").arg(root.radio.query)
                             : qsTr("Y'ye basıp bir istasyon ara.")
        textFormat: Text.PlainText
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 12 }
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: search.bottom; bottom: parent.bottom; margins: 8; topMargin: 4 }
        clip: true
        spacing: 2
        highlightMoveDuration: 120
        boundsBehavior: Flickable.StopAtBounds
        model: root.rows
        // The selection stays on its station when the favourites or the popular ones change.
        onModelChanged: {
            const at = root.rows.findIndex((s) => s.id === root.selectedId)
            currentIndex = root.rows.length === 0 ? -1 : Math.max(0, at)
            root.selectedId = currentIndex >= 0 ? root.rows[currentIndex].id : ""
        }
        delegate: Item {
            id: row
            required property var modelData
            required property int index
            readonly property bool first: index === 0 || index === root.favoriteCount
            width: ListView.view.width
            height: entry.height + (first ? 22 : 0)

            Text {
                x: 4; y: 4
                visible: row.first
                text: root.searching ? qsTr("BULUNANLAR · %1").arg(root.rows.length)
                    : row.index < root.favoriteCount ? qsTr("FAVORİLER · %1").arg(root.favoriteCount)
                    : root.radio.countryName.length > 0 ? qsTr("POPÜLER · %1").arg(root.radio.countryName.toLocaleUpperCase())
                                                        : qsTr("POPÜLER")
                textFormat: Text.PlainText
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
            }
            KListRow {
                id: entry
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                kind: "media"
                rowHeight: 44
                selected: row.ListView.isCurrentItem && !search.typing
                title: row.modelData.name
                subtitle: [root.searching ? row.modelData.country : "", row.modelData.tags].filter(s => s && s.length > 0).join(" · ")
                tag: root.player.state !== "stop" && root.player.streamId === row.modelData.id ? qsTr("çalıyor")
                    : root.searching && root.radio.favorites.some((f) => f.id === row.modelData.id) ? qsTr("favori") : ""
                rightText: [row.modelData.codec, row.modelData.bitrate > 0 ? qsTr("%1 kb/s").arg(row.modelData.bitrate) : ""]
                               .filter(s => s && s.length > 0).join(" ")
                onClicked: {
                    root.select(row.index)
                    list.forceActiveFocus()
                    root.playRow(row.index)
                }
                onPressAndHold: {
                    root.select(row.index)
                    root.toggleFavorite(row.index)
                }
            }
        }
    }
}
