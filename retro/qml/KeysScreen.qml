import QtQuick
import Konsolos.Common
import KonsolosRetro

// Which key is which button, for this game or for every game of its system.
// A on a row waits for the new key; START or SELECT, which cannot be given away, leaves it.
FocusScope {
    id: screen
    objectName: "keysScreen"

    required property var session
    property string systemName: ""

    property int scope: Session.SystemKeys
    property var entries: []
    property int currentRow: 0
    // The button that waits for a key; empty: none.
    property string waiting: ""
    property string message: ""
    property bool confirmReset: false

    signal closed()

    readonly property string scopeName: scope === Session.GameKeys
        ? qsTr("yalnız bu oyun") : systemName !== "" ? qsTr("bütün %1 oyunları").arg(systemName) : qsTr("bütün oyunlar")

    function open() {
        waiting = "";
        message = "";
        confirmReset = false;
        scope = session && session.keysAreChanged(Session.GameKeys) ? Session.GameKeys : Session.SystemKeys;
        refresh();
        currentRow = 0;
        list.positionViewAtBeginning();
        forceActiveFocus();
    }

    function refresh() {
        if (!session)
            return;
        const rows = [{ act: "scope", label: qsTr("Geçerli olduğu yer"), value: scopeName }];
        if (session.hasStick)
            rows.push({ act: "arrows", label: qsTr("Yön tuşları"), value: arrowsName(session.arrowKeys(scope)) });
        for (const row of session.keyRows(scope))
            rows.push({ act: "key", button: row.button, label: row.label, value: row.keys });
        rows.push({ act: "reset", label: qsTr("Varsayılana dön"), value: "" });
        const kept = currentRow;
        entries = rows;
        currentRow = Math.min(kept, rows.length - 1);
        list.positionViewAtIndex(currentRow, ListView.Contain);
    }

    function arrowsName(mode) {
        return mode === "both" ? qsTr("Çubuk ve yön") : mode === "dir" ? qsTr("Yön") : qsTr("Çubuk");
    }

    function move(delta) {
        currentRow = (currentRow + delta + entries.length) % entries.length;
        confirmReset = false;
        message = "";
        list.positionViewAtIndex(currentRow, ListView.Contain);
    }

    function change(delta) {
        const act = entries[currentRow].act;
        if (act === "scope") {
            scope = scope === Session.GameKeys ? Session.SystemKeys : Session.GameKeys;
        } else if (act === "arrows") {
            const modes = ["stick", "both", "dir"];
            const at = modes.indexOf(session.arrowKeys(scope));
            session.setArrowKeys(scope, modes[(at + delta + 3) % 3]);
        } else {
            return;
        }
        message = "";
        refresh();
    }

    function activate(index) {
        currentRow = index;
        const row = entries[index];
        message = "";
        if (row.act === "key") {
            waiting = row.button;
        } else if (row.act !== "reset") {
            change(1);
        } else if (!confirmReset) {
            confirmReset = true;
        } else {
            confirmReset = false;
            session.resetKeys(scope);
            refresh();
            message = qsTr("Varsayılan tuşlar geri geldi");
        }
    }

    function take(nativeScanCode) {
        const button = waiting;
        const row = entries[currentRow];
        const done = session.assignKey(scope, button, nativeScanCode);
        if (!done.ok) {
            message = qsTr("Bu tuş verilemez, başka bir tuşa basın");
            return;
        }
        waiting = "";
        refresh();
        message = done.otherKey !== "" && done.otherLabel !== ""
            ? qsTr("%1 artık %2, %3 artık %4").arg(done.key).arg(row.label).arg(done.otherKey).arg(done.otherLabel)
            : qsTr("%1 artık %2").arg(done.key).arg(row.label);
    }

    Keys.onPressed: (event) => {
        event.accepted = true;
        const b = session ? session.buttonForKey(event.nativeScanCode) : "";
        if (event.isAutoRepeat && waiting !== "")
            return;
        if (waiting !== "") {
            if (event.key === Qt.Key_Escape || b === "START" || b === "SELECT") {
                waiting = "";
                message = "";
            } else {
                take(event.nativeScanCode);
            }
        } else if (event.key === Qt.Key_Escape || b === "B") {
            closed();
        } else if (event.key === Qt.Key_Up || b === "UP") {
            move(-1);
        } else if (event.key === Qt.Key_Down || b === "DOWN") {
            move(1);
        } else if (event.key === Qt.Key_Left || b === "LEFT") {
            change(-1);
        } else if (event.key === Qt.Key_Right || b === "RIGHT") {
            change(1);
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || b === "A") {
            if (!event.isAutoRepeat)
                activate(currentRow);
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.retroPanel
        // Taps do not reach the menu underneath.
        TapHandler {}
    }

    Text {
        id: title
        x: 24
        y: 14
        text: qsTr("Tuşlar")
        color: Theme.retroText
        font {
            family: Theme.display
            pixelSize: 19
            bold: true
        }
    }
    Text {
        objectName: "keysMessage"
        anchors {
            left: title.right
            leftMargin: 16
            right: parent.right
            rightMargin: 24
            baseline: title.baseline
        }
        horizontalAlignment: Text.AlignRight
        text: screen.message
        color: Theme.retroAccent
        elide: Text.ElideRight
        font {
            family: Theme.sans
            pixelSize: 13
        }
    }

    ListView {
        id: list
        anchors {
            top: title.bottom
            topMargin: 10
            left: parent.left
            leftMargin: 12
            right: parent.right
            rightMargin: 12
            bottom: hint.top
            bottomMargin: 8
        }
        clip: true
        spacing: 2
        model: screen.entries

        delegate: MenuRow {
            required property int index
            required property var modelData
            readonly property bool waits: modelData.act === "key" && screen.waiting === modelData.button

            width: list.width
            height: 36
            action: modelData.act
            label: modelData.label
            icon: ""
            current: screen.currentRow === index
            rightText: waits ? qsTr("bir tuşa basın…")
                       : modelData.act === "reset" ? (screen.confirmReset ? qsTr("tekrar bas") : "")
                       : modelData.act === "key" ? (modelData.value !== "" ? modelData.value : "—")
                       : qsTr("◀ %1 ▶").arg(modelData.value)
            onActivated: if (screen.waiting === "") screen.activate(index)
        }
    }

    Text {
        id: hint
        anchors {
            left: parent.left
            leftMargin: 24
            bottom: parent.bottom
            bottomMargin: 14
        }
        readonly property string act: screen.entries.length > 0 ? screen.entries[screen.currentRow].act : ""
        text: screen.waiting !== "" ? qsTr("Yeni tuşa basın · START vazgeç")
              : act === "key" ? qsTr("A tuşu değiştir · B geri")
              : act === "reset" ? qsTr("A varsayılana dön · B geri")
              : qsTr("◀ ▶ değiştir · B geri")
        color: Theme.retroQuiet
        font {
            family: Theme.sans
            pixelSize: 12
        }
    }
}
