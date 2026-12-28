import QtQuick
import Konsolos.Common
import KonsolosRetro

// Quick menu during a game: dimming, actions panel on the left, save slots.
FocusScope {
    id: overlay
    objectName: "pauseOverlay"

    required property var session

    property string title: ""
    property string notice: ""
    property int fastForward: 1
    property int playMinutes: 0
    property bool stateSupported: true
    property SystemInfo info
    property var slots: []
    property int slot: 1
    property int currentRow: 0
    property bool confirmLoad: false

    // Disc set and display settings
    property int diskCount: 0
    property int diskIndex: 0
    property int pendingDisk: -1
    property string smoothing: "smooth"
    property int scaleMode: 0
    property string filter: "none"
    property bool rewindEnabled: true
    property bool rewindSupported: true
    property bool inSettings: false
    property bool inKeys: false
    property bool inCheats: false
    property bool inAchievements: false
    readonly property var achievements: session ? session.achievements : ({})
    property int activeCheats: 0
    property string systemName: ""

    // Sound over Bluetooth: "" asks at the start of the game, "headset", "speaker"
    property string bluetoothSound: ""
    property bool bluetoothRow: false

    readonly property var rows: {
        const list = [
            { act: "resume", label: qsTr("Devam et"), icon: "play" },
            { act: "save", label: qsTr("Durumu kaydet"), icon: "save" },
            { act: "load", label: qsTr("Durumu yükle"), icon: "load" },
            { act: "ff", label: qsTr("Hızlı ileri"), icon: "ff" },
            { act: "camera", label: qsTr("Ekran görüntüsü"), icon: "camera" },
            { act: "volume", label: qsTr("Ses"), icon: "volume" },
            { act: "settings", label: qsTr("Oyun ayarları"), icon: "gear" },
            { act: "exit", label: qsTr("Kaydet ve çık"), icon: "exit" }
        ];
        if (diskCount > 1)
            list.splice(7, 0, { act: "disk", label: qsTr("Disk"), icon: "load" });
        return list;
    }

    readonly property var settingsRows: {
        const list = [
            { act: "keys", label: qsTr("Tuşlar"), icon: "gear" },
            { act: "cheats", label: qsTr("Hileler"), icon: "gear" },
            { act: "smoothing", label: qsTr("Hareket"), icon: "gear" },
            { act: "scale", label: qsTr("Ölçek"), icon: "gear" },
            { act: "filter", label: qsTr("Filtre"), icon: "gear" },
            { act: "rewind", label: qsTr("Geri sarma"), icon: "gear" }
        ];
        if (overlay.achievements.available)
            list.splice(2, 0, { act: "achievements", label: qsTr("Başarımlar"), icon: "gear" });
        if (overlay.bluetoothRow)
            list.push({ act: "bluetooth", label: qsTr("BT sesi"), icon: "gear" });
        return list;
    }

    signal resumeRequested()
    signal fastForwardToggled()
    signal quitRequested()
    signal smoothingRequested(string value)
    signal scaleModeRequested(int mode)
    signal diskSelected(int index)
    signal rewindRequested(bool on)
    signal filterRequested(string value)
    signal bluetoothSoundRequested(string choice)

    VolumeControl { id: volume }

    onVisibleChanged: {
        if (visible) {
            volume.refresh();
            currentRow = 0;
            confirmLoad = false;
            inSettings = false;
            inKeys = false;
            inCheats = false;
            inAchievements = false;
            keys.focus = false;
            cheats.focus = false;
            achievementsPage.focus = false;
            pendingDisk = -1;
            notice = "";
            forceActiveFocus();
        }
    }

    function showNotice(text) {
        if (!text)
            return;
        overlay.notice = text;
        noticeTimer.restart();
    }

    function rowDisabled(act) {
        return !overlay.stateSupported && (act === "save" || act === "load");
    }

    // Rows of the settings that A opens; the others are changed with ◀ ▶.
    function opensPage(act) {
        return act === "keys" || act === "cheats" || act === "achievements";
    }

    function settingsHint(act) {
        if (overlay.opensPage(act))
            return qsTr("A aç · B geri");
        if (act === "rewind" && overlay.rewindSupported)
            return qsTr("Oyunda SELECT + ◀ geri sarar");
        return qsTr("Sol/sağ değiştirir · B geri");
    }

    function smoothingName() {
        return overlay.smoothing === "sharp" ? qsTr("Keskin") : qsTr("Akıcı");
    }

    function scaleName() {
        if (overlay.scaleMode === 1)
            return qsTr("En-boy");
        if (overlay.scaleMode === 2)
            return qsTr("Doldur");
        return qsTr("Tam sayı");
    }

    function shownDisk() {
        return overlay.pendingDisk >= 0 ? overlay.pendingDisk : overlay.diskIndex;
    }

    function rowRightText(act) {
        if (act === "save")
            return qsTr("◀ yuva %1 ▶").arg(overlay.slot);
        if (act === "ff")
            return overlay.fastForward + "×";
        if (act === "load" && overlay.confirmLoad)
            return qsTr("tekrar bas");
        if (act === "volume")
            return !volume.available ? "" : volume.muted ? qsTr("◀ sessiz ▶") : qsTr("◀ %%1 ▶").arg(volume.percent);
        if (act === "disk")
            return qsTr("◀ Disk %1/%2 ▶").arg(overlay.shownDisk() + 1).arg(overlay.diskCount);
        if (act === "smoothing")
            return qsTr("◀ %1 ▶").arg(overlay.smoothingName());
        if (act === "scale")
            return qsTr("◀ %1 ▶").arg(overlay.scaleName());
        if (act === "filter")
            return qsTr("◀ %1 ▶").arg(overlay.filter === "crt" ? qsTr("CRT") : qsTr("Yok"));
        if (act === "rewind")
            return !overlay.rewindSupported ? qsTr("bu oyunda yok")
                   : qsTr("◀ %1 ▶").arg(overlay.rewindEnabled ? qsTr("Açık") : qsTr("Kapalı"));
        if (act === "keys")
            return "›";
        if (act === "achievements")
            return overlay.achievements.status === "ready"
                   ? qsTr("%1/%2 ›").arg(overlay.achievements.unlocked).arg(overlay.achievements.total) : "›";
        if (act === "cheats")
            return overlay.activeCheats > 0 ? qsTr("%n açık ›", "", overlay.activeCheats) : "›";
        if (act === "bluetooth")
            return qsTr("◀ %1 ▶").arg(overlay.bluetoothSound === "headset" ? qsTr("Kulaklık")
                                      : overlay.bluetoothSound === "speaker" ? qsTr("Hoparlör") : qsTr("Sor"));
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

    function model() {
        return overlay.inSettings ? overlay.settingsRows : overlay.rows;
    }

    function moveRow(delta) {
        const count = overlay.model().length;
        overlay.currentRow = (overlay.currentRow + delta + count) % count;
        overlay.confirmLoad = false;
        mismatchTimer.stop();
    }

    function setDisk(delta) {
        if (overlay.diskCount < 2)
            return;
        const base = overlay.shownDisk();
        overlay.pendingDisk = Math.max(0, Math.min(overlay.diskCount - 1, base + delta));
    }

    function changeValue(delta) {
        const list = overlay.model();
        if (overlay.currentRow < 0 || overlay.currentRow >= list.length)
            return;
        const act = list[overlay.currentRow].act;
        if (act === "save" || act === "load")
            overlay.setSlot(overlay.slot + delta);
        else if (act === "volume")
            volume.setPercent(volume.percent + delta * 5);
        else if (act === "disk")
            overlay.setDisk(delta);
        else if (act === "smoothing")
            overlay.smoothingRequested(delta > 0 ? "sharp" : "smooth");
        else if (act === "scale")
            overlay.scaleModeRequested((overlay.scaleMode + delta + 3) % 3);
        else if (act === "filter")
            overlay.filterRequested(overlay.filter === "crt" ? "none" : "crt");
        else if (act === "rewind" && overlay.rewindSupported)
            overlay.rewindRequested(!overlay.rewindEnabled);
        else if (act === "bluetooth") {
            const choices = ["", "headset", "speaker"];
            overlay.bluetoothSoundRequested(choices[(choices.indexOf(overlay.bluetoothSound) + delta + 3) % 3]);
        }
    }

    function close() {
        if (overlay.pendingDisk >= 0 && overlay.pendingDisk !== overlay.diskIndex) {
            overlay.diskSelected(overlay.pendingDisk);
            overlay.pendingDisk = -1;
        }
        overlay.resumeRequested();
    }

    function activate(index) {
        overlay.currentRow = index;
        const list = overlay.model();
        if (index < 0 || index >= list.length)
            return;
        const act = list[index].act;
        if (overlay.rowDisabled(act))
            return;
        if (act === "resume") {
            overlay.close();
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
        } else if (act === "volume") {
            volume.toggleMute();
        } else if (act === "settings") {
            overlay.inSettings = true;
            overlay.currentRow = 0;
        } else if (act === "keys") {
            overlay.inKeys = true;
            keys.open();
        } else if (act === "cheats") {
            overlay.inCheats = true;
            cheats.open();
        } else if (act === "achievements") {
            overlay.inAchievements = true;
            achievementsPage.open();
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
        if (event.key === Qt.Key_Escape || b === "B") {
            if (overlay.inSettings) {
                overlay.inSettings = false;
                overlay.currentRow = 0;
            } else {
                overlay.close();
            }
        } else if (event.key === Qt.Key_Up || b === "UP") {
            overlay.moveRow(-1);
        } else if (event.key === Qt.Key_Down || b === "DOWN") {
            overlay.moveRow(1);
        } else if (event.key === Qt.Key_Left || b === "LEFT") {
            overlay.changeValue(-1);
        } else if (event.key === Qt.Key_Right || b === "RIGHT") {
            overlay.changeValue(1);
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || b === "A") {
            if (!overlay.inSettings || overlay.opensPage(overlay.settingsRows[overlay.currentRow].act))
                overlay.activate(overlay.currentRow);
        } else {
            handled = false;
        }
        event.accepted = handled;
    }

    Timer {
        id: mismatchTimer
        interval: 3000
        onTriggered: overlay.confirmLoad = false
    }

    Timer {
        id: noticeTimer
        interval: 4000
        onTriggered: overlay.notice = ""
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.retroScrim
    }

    // Actions panel on the left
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
                text: overlay.inSettings ? qsTr("Oyun ayarları") : overlay.title
                color: Theme.retroText
                elide: Text.ElideRight
                font {
                    family: Theme.display
                    pixelSize: 19
                    bold: true
                }
            }
            Text {
                text: overlay.inSettings
                      ? overlay.settingsHint(overlay.settingsRows[overlay.currentRow]?.act)
                      : qsTr("Duraklatıldı · bu oturum %n dk", "", overlay.playMinutes)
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
                model: overlay.inSettings ? overlay.settingsRows : overlay.rows
                delegate: MenuRow {
                    required property int index
                    required property var modelData

                    width: menu.width
                    // Eight or nine rows have to fit above the notice and the key hints.
                    height: Math.min(44, (hints.y - 24 - menu.y) / overlay.model().length - menu.spacing)
                    action: modelData.act
                    label: modelData.label
                    icon: modelData.icon
                    current: overlay.currentRow === index
                    disabled: !overlay.inSettings && overlay.rowDisabled(modelData.act)
                    rightText: overlay.rowRightText(modelData.act)
                    rightAlert: !overlay.inSettings && modelData.act === "load"
                                && overlay.confirmLoad
                    onActivated: {
                        if (!overlay.inSettings || overlay.opensPage(modelData.act))
                            overlay.activate(index);
                    }
                }
            }
        }

        Text {
            id: noticeText
            anchors {
                left: panel.left
                leftMargin: 16
                right: panel.right
                rightMargin: 16
                bottom: hints.top
                bottomMargin: 6
            }
            text: overlay.notice
            visible: text.length > 0
            wrapMode: Text.WordWrap
            color: Theme.danger
            font {
                family: Theme.sans
                pixelSize: 12
            }
        }

        MenuHints {
            id: hints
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

    // Top right: battery and clock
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
            // Only the clock is shown if the device reports no battery level.
            text: overlay.info && overlay.info.batteryPercent >= 0
                  ? qsTr("%1 · %2").arg(qsTr("%%1").arg(overlay.info.batteryPercent)).arg(clock)
                  : clock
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

    // Save slots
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

    KeysScreen {
        id: keys
        anchors.fill: parent
        visible: overlay.inKeys
        session: overlay.session
        systemName: overlay.systemName
        onClosed: {
            overlay.inKeys = false;
            keys.focus = false;
            overlay.forceActiveFocus();
        }
    }

    CheatsScreen {
        id: cheats
        anchors.fill: parent
        visible: overlay.inCheats
        session: overlay.session
        onClosed: {
            overlay.inCheats = false;
            cheats.focus = false;
            overlay.forceActiveFocus();
        }
    }

    AchievementsScreen {
        id: achievementsPage
        anchors.fill: parent
        visible: overlay.inAchievements
        session: overlay.session
        onClosed: {
            overlay.inAchievements = false;
            achievementsPage.focus = false;
            overlay.forceActiveFocus();
        }
    }
}
