import QtQuick
import Konsolos.Common
import KonsolosRetro

// The cheat codes of this game: A turns one on or off, X deletes it, the last row adds one.
FocusScope {
    id: screen
    objectName: "cheatsScreen"

    required property var session
    property bool adding: false
    property int confirmDelete: -1

    readonly property alias entries: page.entries
    readonly property alias currentRow: page.currentRow
    readonly property var row: page.entries[page.currentRow] ?? null

    signal closed()

    function open() {
        adding = false;
        page.currentRow = 0;
        page.message = "";
        refresh();
        forceActiveFocus();
    }

    function refresh() {
        confirmDelete = -1;
        const rows = [];
        const cheats = session ? session.cheats() : [];
        for (const cheat of cheats)
            rows.push({ act: "cheat", label: cheat.name, code: cheat.code, on: cheat.on,
                        value: cheat.on ? qsTr("Açık") : qsTr("Kapalı") });
        rows.push({ act: "add", label: qsTr("Hile ekle"), value: "" });
        page.show(rows);
    }

    function move(delta) {
        confirmDelete = -1;
        page.message = "";
        page.move(delta);
    }

    function activate(index) {
        page.currentRow = index;
        page.message = "";
        confirmDelete = -1;
        if (page.entries[index].act === "add") {
            adding = true;
            form.open();
        } else {
            session.setCheat(index, !page.entries[index].on);
            refresh();
        }
    }

    // Asks first: the same key again.
    function erase() {
        if (!row || row.act !== "cheat")
            return;
        if (confirmDelete !== page.currentRow) {
            confirmDelete = page.currentRow;
            page.message = qsTr("Silmek için X'e tekrar basın");
            return;
        }
        const name = row.label;
        session.removeCheat(page.currentRow);
        refresh();
        page.message = qsTr("%1 silindi").arg(name);
    }

    Keys.onPressed: (event) => {
        if (adding)
            return;
        event.accepted = true;
        const b = session ? session.buttonForKey(event.nativeScanCode) : "";
        if (event.key === Qt.Key_Escape || b === "B")
            closed();
        else if (event.key === Qt.Key_Up || b === "UP")
            move(-1);
        else if (event.key === Qt.Key_Down || b === "DOWN")
            move(1);
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || b === "A") {
            if (!event.isAutoRepeat)
                activate(page.currentRow);
        } else if (b === "X" && !event.isAutoRepeat) {
            erase();
        }
    }

    MenuPage {
        id: page
        anchors.fill: parent
        title: qsTr("Hileler")
        hint: screen.row && screen.row.act === "cheat"
              ? qsTr("A aç/kapat · X sil · B geri · kod %1").arg(screen.row.code) : qsTr("A ekle · B geri")
        onActivated: (index) => screen.activate(index)
    }

    MenuForm {
        id: form
        anchors.fill: parent
        visible: screen.adding
        session: screen.session
        title: qsTr("Hile ekle")
        note: qsTr("Game Genie, Action Replay ya da GameShark kodu. Birden çok parçası varsa aralarına + koyun.")
        fields: [{ label: qsTr("Ad") }, { label: qsTr("Kod") }]
        onAccepted: (values) => {
            if (!screen.session.addCheat(values[0], values[1])) {
                error = qsTr("Kod boş olamaz");
                go(1);
                return;
            }
            screen.leaveForm();
            page.currentRow = Math.max(0, screen.entries.length - 2);
            page.show(screen.entries);
        }
        onCanceled: screen.leaveForm()
    }

    function leaveForm() {
        adding = false;
        form.focus = false;
        refresh();
        forceActiveFocus();
    }
}
