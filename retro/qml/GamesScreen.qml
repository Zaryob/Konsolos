import QtQuick
import Konsolos.Common

// Game list: rows on the left, the details panel on the right.
Item {
    id: root
    objectName: "gamesScreen"

    property SystemInfo info
    property string systemId: ""
    property string filter: "all"
    property var items: []
    property int currentIndex: 0
    property string errorText: ""

    signal backRequested()

    // Starts a game; false when it could not be started.
    property var start: (game, resumeAuto) => app.play(game, resumeAuto)
    property bool headset: false

    readonly property var filterOrder: ["all", "fav", "recent"]
    readonly property var systemMap: {
        const list = app.library.systems;
        for (let i = 0; i < list.length; ++i) {
            if (list[i].id === root.systemId)
                return list[i];
        }
        return null;
    }
    readonly property string systemName: systemMap ? systemMap.name : root.systemId
    readonly property int totalCount: systemMap ? systemMap.gameCount : 0
    readonly property int favoriteCount: systemMap ? systemMap.favoriteCount : 0
    readonly property var current: (root.currentIndex >= 0 && root.currentIndex < root.items.length)
        ? root.items[root.currentIndex] : null
    readonly property string currentPath: current ? current.relPath : ""

    focus: true

    Component.onCompleted: {
        forceActiveFocus();
        reload(false);
    }

    onCurrentIndexChanged: if (list) list.positionViewAtIndex(currentIndex, ListView.Contain)

    Connections {
        target: app.library

        function onChanged() { root.reload(true) }
    }

    Timer {
        id: errorTimer
        interval: 3000
        onTriggered: root.errorText = ""
    }

    function reload(keep) {
        const path = keep ? root.currentPath : "";
        const list = app.library.games(root.systemId, root.filter);
        root.items = list;
        if (list.length === 0) {
            root.currentIndex = 0;
            return;
        }
        let index = 0;
        if (path.length > 0) {
            for (let i = 0; i < list.length; ++i) {
                if (list[i].relPath === path) {
                    index = i;
                    break;
                }
            }
        }
        root.currentIndex = Math.min(index, list.length - 1);
    }

    function setFilter(name) {
        if (root.filter === name)
            return;
        root.filter = name;
        root.reload(false);
    }

    function cycleFilter(delta) {
        let index = root.filterOrder.indexOf(root.filter);
        if (index < 0)
            index = 0;
        index = (index + delta + root.filterOrder.length) % root.filterOrder.length;
        root.setFilter(root.filterOrder[index]);
    }

    function setCurrent(index) {
        if (index < 0 || index >= root.items.length)
            return;
        root.currentIndex = index;
    }

    function moveBy(delta) {
        if (root.items.length === 0)
            return;
        root.setCurrent(Math.max(0, Math.min(root.items.length - 1, root.currentIndex + delta)));
    }

    function playCurrent() {
        if (!root.current)
            return;
        root.errorText = "";
        if (!root.start(root.current, false))
            root.showError();
    }

    function showError() {
        root.errorText = app.lastError;
        errorTimer.restart();
    }

    function toggleFavorite() {
        if (!root.current)
            return;
        app.library.toggleFavorite(root.current.relPath);
    }

    function jumpToLetter(letter) {
        const needle = letter.toLocaleLowerCase();
        for (let i = 0; i < root.items.length; ++i) {
            const title = root.items[i].title;
            if (title && title.toLocaleLowerCase().startsWith(needle)) {
                root.setCurrent(i);
                return;
            }
        }
    }

    Keys.onPressed: (event) => {
        const button = app.buttonForKey(event.nativeScanCode);
        if (event.key === Qt.Key_Up || button === "UP") {
            root.moveBy(-1);
            event.accepted = true;
        } else if (event.key === Qt.Key_Down || button === "DOWN") {
            root.moveBy(1);
            event.accepted = true;
        } else if (event.key === Qt.Key_PageUp || button === "L") {
            root.moveBy(-7);
            event.accepted = true;
        } else if (event.key === Qt.Key_PageDown || button === "R") {
            root.moveBy(7);
            event.accepted = true;
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || button === "A") {
            root.playCurrent();
            event.accepted = true;
        } else if (button === "X") {
            root.toggleFavorite();
            event.accepted = true;
        } else if (event.key === Qt.Key_Escape || button === "B") {
            root.backRequested();
            event.accepted = true;
        } else if (event.key === Qt.Key_Left || button === "LEFT") {
            root.cycleFilter(-1);
            event.accepted = true;
        } else if (event.key === Qt.Key_Right || button === "RIGHT") {
            root.cycleFilter(1);
            event.accepted = true;
        } else if (button === "" && event.text.length === 1
                   && event.text.toLocaleLowerCase() !== event.text.toLocaleUpperCase()) {
            root.jumpToLetter(event.text);
            event.accepted = true;
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.retroBg
    }

    ConsoleStatusBar {
        id: statusBar
        width: parent.width
        title: qsTr("KONSOL")
        info: root.info
        headset: root.headset
    }

    Item {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: statusBar.bottom
        height: 44

        Item {
            id: backButton
            width: 44
            height: 44
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.verticalCenter: parent.verticalCenter

            Text {
                anchors.centerIn: parent
                text: "\u2039"
                color: Theme.retroText
                font {
                    family: Theme.sans
                    pixelSize: 28
                    bold: true
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: root.backRequested()
            }
        }

        Text {
            id: titleText
            anchors.left: backButton.right
            anchors.leftMargin: 10
            anchors.right: chips.left
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: root.systemName
            elide: Text.ElideRight
            color: Theme.retroText
            font {
                family: Theme.display
                pixelSize: 20
                bold: true
            }
        }

        Row {
            id: chips
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6

            FilterChip {
                text: qsTr("Tümü %n", "", root.totalCount)
                selected: root.filter === "all"
                onClicked: root.setFilter("all")
            }
            FilterChip {
                text: qsTr("Favoriler %n", "", root.favoriteCount)
                selected: root.filter === "fav"
                onClicked: root.setFilter("fav")
            }
            FilterChip {
                text: qsTr("Son")
                selected: root.filter === "recent"
                onClicked: root.setFilter("recent")
            }
        }
    }

    Row {
        id: body
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        anchors.bottom: hintBar.top
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 4
        anchors.bottomMargin: 10
        spacing: 12

        ListView {
            id: list
            objectName: "gameList"
            width: 286
            height: parent.height
            clip: true
            spacing: 4
            model: root.items

            delegate: GameRow {
                required property int index
                required property var modelData

                width: list.width
                title: modelData.title
                favorite: modelData.favorite
                selected: index === root.currentIndex
                dimmed: index < root.currentIndex

                onTapped: {
                    if (index === root.currentIndex)
                        root.playCurrent();
                    else
                        root.setCurrent(index);
                }
            }
        }

        GameDetail {
            id: detail
            width: parent.width - 286 - 12
            height: parent.height
            game: root.current
            errorText: root.errorText
            onPlayRequested: root.playCurrent()
            onFavoriteRequested: root.toggleFavorite()
        }
    }

    ConsoleHintBar {
        id: hintBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.retroHintBarHeight

        ConsoleKeyHint { key: "▲▼"; label: qsTr("Oyun") }
        ConsoleKeyHint { key: "L R"; label: qsTr("Sayfa") }
        ConsoleKeyHint { key: "A"; label: qsTr("Oyna"); accent: true }
        ConsoleKeyHint { key: "X"; label: qsTr("Favori") }
        ConsoleKeyHint { key: "a–z"; label: qsTr("Harfe atla") }
        trailing: ConsoleKeyHint { key: "B"; label: qsTr("Geri") }
    }
}
