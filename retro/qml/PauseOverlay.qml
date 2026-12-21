import QtQuick
import Konsolos.Common
import KonsolosRetro

// Oyun içi hızlı menü: karartma, sol eylem paneli, kayıt yuvaları.
FocusScope {
    id: overlay
    objectName: "pauseOverlay"

    required property var session

    property string title: ""
    property int fastForward: 1
    property int playMinutes: 0
    property bool stateSupported: true
    property SystemInfo info
    property var slots: []
    property int slot: 1
    property int currentRow: 0
    property bool confirmLoad: false

    readonly property var rows: [
        { act: "resume", label: qsTr("Devam et"), icon: "play" },
        { act: "save", label: qsTr("Durumu kaydet"), icon: "save" },
        { act: "load", label: qsTr("Durumu yükle"), icon: "load" },
        { act: "ff", label: qsTr("Hızlı ileri"), icon: "ff" },
        { act: "camera", label: qsTr("Ekran görüntüsü"), icon: "camera" },
        { act: "settings", label: qsTr("Oyun ayarları"), icon: "gear" },
        { act: "exit", label: qsTr("Kaydet ve çık"), icon: "exit" }
    ]

    signal resumeRequested()
    signal fastForwardToggled()
    signal quitRequested()

    onVisibleChanged: {
        if (visible) {
            currentRow = 0;
            confirmLoad = false;
            forceActiveFocus();
        }
    }

    function rowDisabled(act) {
        if (act === "settings")
            return true;
        return !overlay.stateSupported && (act === "save" || act === "load");
    }

    function rowRightText(act) {
        if (act === "save")
            return qsTr("◀ yuva %1 ▶").arg(overlay.slot);
        if (act === "ff")
            return overlay.fastForward + "×";
        if (act === "load" && overlay.confirmLoad)
            return qsTr("tekrar bas");
        return "";
    }

    function slotData(n) {
        for (let i = 0; i < overlay.slots.length; ++i) {
            const s = overlay.slots[i];
            if (s.slot === n)
                return s;
        }
        return null;
    }

    function relativeTime(when) {
        if (!when || typeof when.getTime !== "function" || isNaN(when.getTime()))
            return "";
        const now = new Date();
        const minutes = Math.floor((now.getTime() - when.getTime()) / 60000);
        if (minutes < 1)
            return qsTr("şimdi");
        if (minutes < 60)
            return qsTr("%n dk", "", minutes);
        const sameDay = when.getFullYear() === now.getFullYear()
                     && when.getMonth() === now.getMonth()
                     && when.getDate() === now.getDate();
        if (sameDay)
            return qsTr("%n sa", "", Math.floor(minutes / 60));
        const yesterday = new Date(now.getFullYear(), now.getMonth(), now.getDate() - 1);
        if (when.getFullYear() === yesterday.getFullYear()
            && when.getMonth() === yesterday.getMonth()
            && when.getDate() === yesterday.getDate())
            return qsTr("dün");
        return qsTr("%n gün", "", Math.max(1, Math.floor(minutes / 1440)));
    }

    function setSlot(n) {
        overlay.slot = Math.max(1, Math.min(3, n));
        overlay.confirmLoad = false;
        mismatchTimer.stop();
    }

    function moveRow(delta) {
        const count = overlay.rows.length;
        overlay.currentRow = (overlay.currentRow + delta + count) % count;
        overlay.confirmLoad = false;
        mismatchTimer.stop();
    }

    function stepSlot(delta) {
        const act = overlay.rows[overlay.currentRow].act;
        if (act !== "save" && act !== "load")
            return;
        overlay.setSlot(overlay.slot + delta);
    }

    function activate(index) {
        overlay.currentRow = index;
        const act = overlay.rows[index].act;
        if (overlay.rowDisabled(act))
            return;
        if (act === "resume") {
            overlay.resumeRequested();
        } else if (act === "save") {
            if (overlay.session)
                overlay.session.saveState(overlay.slot);
        } else if (act === "load") {
            overlay.loadSlot();
        } else if (act === "ff") {
            overlay.fastForwardToggled();
        } else if (act === "camera") {
            if (overlay.session)
                overlay.session.saveScreenshot();
        } else if (act === "exit") {
            overlay.quitRequested();
        }
    }

    function loadSlot() {
        if (!overlay.session)
            return;
        const data = overlay.slotData(overlay.slot);
        const mismatch = data !== null && data.versionMismatch === true;
        if (mismatch && !overlay.confirmLoad) {
            overlay.confirmLoad = true;
            mismatchTimer.restart();
            return;
        }
        const result = overlay.session.loadState(overlay.slot, mismatch);
        overlay.confirmLoad = false;
        mismatchTimer.stop();
        if (result === Session.LoadOk)
            overlay.resumeRequested();
    }

    Keys.onPressed: (event) => {
        const b = overlay.session ? overlay.session.buttonForKey(event.nativeScanCode) : "";
        let handled = true;
        if (event.key === Qt.Key_Up || b === "UP")
            overlay.moveRow(-1);
        else if (event.key === Qt.Key_Down || b === "DOWN")
            overlay.moveRow(1);
        else if (event.key === Qt.Key_Left || b === "LEFT")
            overlay.stepSlot(-1);
        else if (event.key === Qt.Key_Right || b === "RIGHT")
            overlay.stepSlot(1);
        else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || b === "A")
            overlay.activate(overlay.currentRow);
        else if (event.key === Qt.Key_Escape || b === "B")
            overlay.resumeRequested();
        else
            handled = false;
        event.accepted = handled;
    }

    Timer {
        id: mismatchTimer
        interval: 3000
        onTriggered: overlay.confirmLoad = false
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.retroScrim
    }

    // Sol eylem paneli
    Rectangle {
        id: panel
        width: 262
        anchors {
            left: parent.left
            top: parent.top
            bottom: parent.bottom
        }
        color: Theme.retroPanel

        Column {
            id: header
            x: 16
            y: 14
            width: panel.width - 32
            spacing: 2
            bottomPadding: 8

            Text {
                width: parent.width
                text: overlay.title
                color: Theme.retroText
                elide: Text.ElideRight
                font {
                    family: Theme.display
                    pixelSize: 19
                    bold: true
                }
            }
            Text {
                text: qsTr("Duraklatıldı · bu oturum %n dk", "", overlay.playMinutes)
                color: Theme.retroQuiet
                font {
                    family: Theme.sans
                    pixelSize: 12
                }
            }
        }

        Column {
            id: menu
            anchors {
                top: header.bottom
                topMargin: 4
                left: panel.left
                leftMargin: 12
            }
            width: panel.width - 24
            spacing: 4

            Repeater {
                model: overlay.rows
                delegate: MenuRow {
                    required property int index
                    required property var modelData

                    width: menu.width
                    action: modelData.act
                    label: modelData.label
                    icon: modelData.icon
                    current: overlay.currentRow === index
                    disabled: overlay.rowDisabled(modelData.act)
                    rightText: overlay.rowRightText(modelData.act)
                    rightAlert: modelData.act === "load" && overlay.confirmLoad
                    onActivated: overlay.activate(index)
                }
            }
        }

        MenuHints {
            anchors {
                left: panel.left
                leftMargin: 16
                right: panel.right
                rightMargin: 16
                bottom: panel.bottom
                bottomMargin: 14
            }
        }
    }

    // Sağ üst: pil ve saat
    Row {
        id: status
        anchors {
            top: parent.top
            topMargin: 10
            right: parent.right
            rightMargin: 14
        }
        spacing: 4

        Item {
            id: batteryIcon
            width: 22
            height: 12
            visible: overlay.info ? overlay.info.batteryPercent >= 0 : false

            Rectangle {
                x: 0
                y: 0
                width: 20
                height: 12
                radius: 2
                color: "transparent"
                border.width: 1.5
                border.color: Theme.retroSoft
            }
            Rectangle {
                x: 2
                y: 2
                height: 8
                width: overlay.info && overlay.info.batteryPercent >= 0
                       ? Math.max(1, Math.round(16 * overlay.info.batteryPercent / 100))
                       : 0
                color: overlay.info && overlay.info.batteryPercent >= 0
                       && overlay.info.batteryPercent <= 15 ? Theme.danger : Theme.retroSoft
            }
            Rectangle {
                x: 20
                y: 4
                width: 2
                height: 4
                color: Theme.retroSoft
            }
        }

        Text {
            id: statusText
            property string clock: Qt.formatTime(new Date(), "HH:mm")
            text: qsTr("%1 · %2")
                      .arg(overlay.info && overlay.info.batteryPercent >= 0
                           ? "%" + overlay.info.batteryPercent
                           : qsTr("pil ?"))
                      .arg(clock)
            color: Theme.retroSoft
            font {
                family: Theme.sans
                pixelSize: 12
            }

            Timer {
                interval: 10000
                running: overlay.visible
                repeat: true
                onTriggered: statusText.clock = Qt.formatTime(new Date(), "HH:mm")
            }
        }
    }

    // Kayıt yuvaları
    Column {
        id: slotArea
        anchors {
            left: parent.left
            leftMargin: 280
            right: parent.right
            rightMargin: 14
            bottom: parent.bottom
            bottomMargin: 14
        }
        spacing: 8

        Text {
            text: qsTr("Kayıt yuvaları")
            color: Theme.retroSoft
            font {
                family: Theme.sans
                pixelSize: 12
                weight: Font.DemiBold
            }
        }

        Row {
            id: slotRow
            width: slotArea.width
            spacing: 8

            Repeater {
                model: overlay.slots
                delegate: SlotCard {
                    required property int index
                    required property var modelData

                    width: (slotRow.width - 16) / 3
                    slot: modelData.slot
                    hasState: modelData.exists === true
                    thumbnail: modelData.thumbnail
                    when: overlay.relativeTime(modelData.time)
                    mismatch: modelData.versionMismatch === true
                    selected: overlay.slot === modelData.slot

                    TapHandler {
                        onTapped: overlay.setSlot(modelData.slot)
                    }
                }
            }
        }
    }
}
