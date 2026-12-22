import QtQuick
import Konsolos.Common

// Emulators that can be installed: pick one, A installs or removes it.
Item {
    id: root
    objectName: "emulatorsScreen"

    property SystemInfo info
    property int currentIndex: 0
    property string selectedCore: ""
    property string notice: ""
    property bool noticeIsError: false
    // A question waiting for an answer: { text, core, action }
    property var question: null

    signal backRequested()

    readonly property var manager: app.emulators
    // The first row installs the common systems at once, while any of them is missing.
    readonly property var rows: {
        const list = manager.entries.slice();
        if (manager.basicMissing)
            list.unshift({ "core": "", "basic": true });
        return list;
    }
    readonly property var current: (currentIndex >= 0 && currentIndex < rows.length)
        ? rows[currentIndex] : null

    focus: true

    Component.onCompleted: {
        forceActiveFocus();
        manager.refresh();
    }

    // The basic row comes and goes; stay on the same emulator.
    onRowsChanged: {
        let index = -1;
        for (let i = 0; i < rows.length; ++i) {
            if (rows[i].core === selectedCore) {
                index = i;
                break;
            }
        }
        currentIndex = index >= 0 ? index : Math.max(0, Math.min(rows.length - 1, currentIndex));
        selectedCore = rows.length > 0 ? rows[currentIndex].core : "";
        Qt.callLater(showCurrent);   // a new model starts at the top
    }

    onCurrentIndexChanged: showCurrent()

    function showCurrent() {
        list.positionViewAtIndex(currentIndex, ListView.Contain);
    }

    Connections {
        target: root.manager

        function onFinished(ok, message) {
            root.notice = message;
            root.noticeIsError = !ok;
        }

        function onBusyChanged() {
            if (root.manager.busy)
                root.notice = "";
        }
    }

    function select(index) {
        if (index < 0 || index >= rows.length)
            return;
        currentIndex = index;
        selectedCore = rows[index].core;
    }

    function moveBy(delta) {
        select(Math.max(0, Math.min(rows.length - 1, currentIndex + delta)));
    }

    function sizeText(kb) {
        return kb >= 1024 ? qsTr("%1 MB").arg(Number(kb / 1024).toLocaleString(Qt.locale(), "f", 1))
                          : qsTr("%1 KB").arg(kb);
    }

    function noteFor(entry) {
        if (entry.basic)
            return qsTr("NES, SNES, Game Boy, GBA, Mega Drive, PlayStation · 5 MB'tan az");
        const parts = [];
        parts.push(entry.fromSource ? qsTr("Cihazda derlenir, uzun sürer") : sizeText(entry.sizeKb));
        parts.push(entry.core);
        if (entry.bios.length > 0)
            parts.push(qsTr("BIOS dosyası isteyebilir"));
        return parts.join(" · ");
    }

    function isActive(entry) {
        return manager.busy && !entry.basic && manager.activeCores.indexOf(entry.core) >= 0;
    }

    function stateFor(entry) {
        if (isActive(entry))
            return qsTr("Sürüyor…");
        if (entry.basic || entry.state === "available")
            return qsTr("Kur");
        return qsTr("Kurulu");
    }

    function activate() {
        const entry = current;
        if (!entry || manager.busy)
            return;
        notice = "";
        if (entry.basic) {
            manager.installBasic();
        } else if (entry.state === "installed") {
            question = {
                "text": qsTr("%1 kaldırılsın mı? Oyunlarınız ve kayıtlarınız silinmez.").arg(entry.name),
                "core": entry.core, "action": "remove"
            };
        } else if (entry.state === "other") {
            notice = qsTr("%1 elle kurulmuş; buradan kaldırılamaz.").arg(entry.name);
            noticeIsError = false;
        } else if (entry.fromSource) {
            question = {
                "text": qsTr("%1 bu cihazda derlenecek. Uzun sürer; cihazı prize takın ve konsolu kapatmayın. Başlansın mı?").arg(entry.name),
                "core": entry.core, "action": "install"
            };
        } else {
            manager.install(entry.core);
        }
    }

    function answer(yes) {
        const asked = question;
        question = null;
        if (!yes || !asked)
            return;
        if (asked.action === "remove")
            manager.remove(asked.core);
        else
            manager.install(asked.core);
    }

    Keys.onPressed: (event) => {
        const button = app.buttonForKey(event.nativeScanCode);
        const accept = event.key === Qt.Key_Return || event.key === Qt.Key_Enter || button === "A";
        const back = event.key === Qt.Key_Escape || button === "B";
        if (root.question !== null) {
            if (accept || back)
                root.answer(accept);
            event.accepted = true;
        } else if (event.key === Qt.Key_Up || button === "UP") {
            root.moveBy(-1);
            event.accepted = true;
        } else if (event.key === Qt.Key_Down || button === "DOWN") {
            root.moveBy(1);
            event.accepted = true;
        } else if (event.key === Qt.Key_PageUp || button === "L") {
            root.moveBy(-6);
            event.accepted = true;
        } else if (event.key === Qt.Key_PageDown || button === "R") {
            root.moveBy(6);
            event.accepted = true;
        } else if (accept) {
            root.activate();
            event.accepted = true;
        } else if (button === "X") {
            root.manager.cancel();
            event.accepted = true;
        } else if (back) {
            root.backRequested();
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
                font { family: Theme.sans; pixelSize: 28; bold: true }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: root.backRequested()
            }
        }

        Text {
            anchors.left: backButton.right
            anchors.leftMargin: 10
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Emülatörler")
            elide: Text.ElideRight
            color: Theme.retroText
            font { family: Theme.display; pixelSize: 20; bold: true }
        }
    }

    ListView {
        id: list
        objectName: "emulatorList"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        anchors.bottom: footer.top
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 4
        anchors.bottomMargin: 8
        clip: true
        spacing: 6
        model: root.rows
        // The footer takes room from the list; keep the selected row in sight.
        onHeightChanged: root.showCurrent()

        delegate: EmulatorRow {
            required property int index
            required property var modelData

            width: list.width
            icon: modelData.basic ? "" : modelData.folders[0]
            title: modelData.basic ? qsTr("Temel sistemlerin hepsini kur") : modelData.name
            note: root.noteFor(modelData)
            stateText: root.stateFor(modelData)
            installed: !modelData.basic && modelData.state !== "available"
            working: root.isActive(modelData)
            selected: index === root.currentIndex

            onTapped: {
                if (root.question !== null)
                    return;
                if (index === root.currentIndex)
                    root.activate();
                else
                    root.select(index);
            }
        }
    }

    Text {
        anchors.centerIn: list
        width: list.width - 80
        visible: root.manager.entries.length === 0
        text: !root.manager.loaded ? qsTr("Liste hazırlanıyor…")
            : root.manager.toolFound ? qsTr("Emülatör listesi alınamadı.")
            : qsTr("konsolos-emulator bulunamadı.")
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        color: Theme.retroQuiet
        font { family: Theme.sans; pixelSize: 14 }
    }

    // Question, progress or result, above the hints.
    Rectangle {
        id: footer
        objectName: "emulatorFooter"
        readonly property bool shown: root.question !== null || root.manager.busy || root.notice.length > 0

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: hintBar.top
        height: shown ? Math.max(40, footerText.implicitHeight + 20) : 0
        visible: shown
        color: root.question !== null ? Theme.retroChip : Theme.retroPanel

        Text {
            id: footerText
            anchors.left: parent.left
            anchors.right: answers.visible ? answers.left : parent.right
            anchors.leftMargin: 20
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: root.question !== null ? root.question.text
                : root.manager.busy ? (root.manager.activity.length > 0 ? root.manager.activity : qsTr("Başlıyor…"))
                : root.notice
            wrapMode: Text.WordWrap
            maximumLineCount: 3
            elide: Text.ElideRight
            color: root.question === null && !root.manager.busy && root.noticeIsError
                ? Theme.retroExit : Theme.retroText
            font { family: Theme.sans; pixelSize: 13 }
        }

        Row {
            id: answers
            visible: root.question !== null
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            FilterChip { text: qsTr("Evet"); selected: true; onClicked: root.answer(true) }
            FilterChip { text: qsTr("Hayır"); onClicked: root.answer(false) }
        }
    }

    ConsoleHintBar {
        id: hintBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.retroHintBarHeight

        ConsoleKeyHint { key: "▲▼"; label: qsTr("Seç"); visible: root.question === null }
        ConsoleKeyHint {
            key: "A"
            label: root.question !== null ? qsTr("Evet")
                 : root.current && root.current.state === "installed" ? qsTr("Kaldır") : qsTr("Kur")
            accent: true
            visible: root.question !== null || !root.manager.busy
        }
        ConsoleKeyHint { key: "X"; label: qsTr("Durdur"); visible: root.question === null && root.manager.busy }
        trailing: ConsoleKeyHint { key: "B"; label: root.question !== null ? qsTr("Hayır") : qsTr("Geri") }
    }
}
