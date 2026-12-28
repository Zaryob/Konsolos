import QtQuick
import Konsolos.Common

// Choosing a system: the current one in the middle, its neighbours at the sides, a card to continue below.
Item {
    id: root
    objectName: "systemsScreen"

    property SystemInfo info
    property int currentIndex: 0

    // Starts a game; false when it could not be started.
    property var start: (game, resumeAuto) => app.play(game, resumeAuto)
    property bool headset: false

    signal systemActivated(string systemId)
    signal emulatorsRequested()

    readonly property var systems: app.library.systems
    readonly property int systemCount: systems.length
    readonly property int totalGames: app.library.totalGames
    readonly property bool noCores: app.library.coreCount === 0
    readonly property var cont: app.library.continueGame
    readonly property bool hasContinue: cont !== undefined && cont !== null && cont.title !== undefined

    focus: true

    Component.onCompleted: forceActiveFocus()

    onSystemCountChanged: if (currentIndex > systemCount - 1) currentIndex = Math.max(0, systemCount - 1)

    function currentSystem() {
        return (currentIndex >= 0 && currentIndex < systemCount) ? systems[currentIndex] : null;
    }

    function move(delta) {
        if (systemCount === 0)
            return;
        currentIndex = Math.max(0, Math.min(systemCount - 1, currentIndex + delta));
    }

    function activate() {
        if (noCores) {
            emulatorsRequested();
            return;
        }
        const system = currentSystem();
        if (system && system.gameCount > 0)
            systemActivated(system.id);
    }

    function resume() {
        if (hasContinue)
            start(cont, true);
    }

    function relativeTime(value) {
        const stamp = new Date(value).getTime();
        if (isNaN(stamp))
            return "";
        const minutes = Math.floor(Math.max(0, Date.now() - stamp) / 60000);
        if (minutes < 1)
            return qsTr("az önce");
        if (minutes < 60)
            return qsTr("%n dk önce", "", minutes);
        const hours = Math.floor(minutes / 60);
        if (hours < 24)
            return qsTr("%n sa önce", "", hours);
        return qsTr("%n gün önce", "", Math.floor(hours / 24));
    }

    // SELECT continues the last game, but only when it is released: until then it may still
    // become SELECT+START, or a long press that goes to the home screen.
    property bool selectDown: false
    property bool selectUsed: false

    onActiveFocusChanged: if (!activeFocus) selectDown = false

    Timer {
        id: selectHold
        interval: 600    // the shell's long press
        onTriggered: root.selectUsed = true
    }

    Keys.onReleased: (event) => {
        if (event.isAutoRepeat || app.buttonForKey(event.nativeScanCode) !== "SELECT")
            return;
        event.accepted = true;
        selectHold.stop();
        const tapped = root.selectDown && !root.selectUsed;
        root.selectDown = false;
        if (tapped)
            root.resume();
    }

    Keys.onPressed: (event) => {
        const button = app.buttonForKey(event.nativeScanCode);
        if (root.selectDown && button !== "SELECT")
            root.selectUsed = true;
        if (event.key === Qt.Key_Left || button === "LEFT") {
            root.move(-1);
            event.accepted = true;
        } else if (event.key === Qt.Key_Right || button === "RIGHT") {
            root.move(1);
            event.accepted = true;
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || button === "A") {
            root.activate();
            event.accepted = true;
        } else if (button === "X") {
            root.emulatorsRequested();
            event.accepted = true;
        } else if (button === "SELECT") {
            if (!event.isAutoRepeat) {
                root.selectDown = true;
                root.selectUsed = false;
                selectHold.restart();
            }
            event.accepted = true;
        } else if (button === "START") {
            // No game is running here, so SELECT+START leaves, as it does in the shell.
            if (root.selectDown)
                app.quitToShell();
            event.accepted = true;
        } else if (event.key === Qt.Key_Escape || button === "B") {
            // B held in a list goes back one screen, not out of the console as well.
            if (!event.isAutoRepeat)
                app.quitToShell();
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

        Text {
            id: headerTitle
            anchors.left: parent.left
            anchors.leftMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Sistemler")
            color: Theme.retroText
            font {
                family: Theme.display
                pixelSize: 26
                bold: true
            }
        }

        Text {
            anchors.left: headerTitle.right
            anchors.leftMargin: 12
            anchors.baseline: headerTitle.baseline
            text: qsTr("%n sistem", "", root.systemCount) + " · "
                  + qsTr("%n oyun", "", root.totalGames)
            color: Theme.retroQuiet
            font {
                family: Theme.sans
                pixelSize: 13
            }
        }

        FilterChip {
            objectName: "emulatorsButton"
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Emülatörler")
            onClicked: root.emulatorsRequested()
        }
    }

    Item {
        id: carousel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        height: 262
        clip: true

        Repeater {
            model: root.systems

            delegate: Item {
                id: cardItem
                required property int index
                required property var modelData

                readonly property int rel: index - root.currentIndex

                visible: rel >= -2 && rel <= 2
                width: rel === 0 ? 260 : 150
                height: rel === 0 ? 250 : 190
                y: rel === 0 ? 0 : 36
                x: rel === 0 ? 190 : rel === -1 ? 24 : rel === 1 ? 466 : rel === -2 ? -70 : 632

                Behavior on x { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
                Behavior on y { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }

                SystemCard {
                    anchors.fill: parent
                    system: cardItem.modelData
                    center: cardItem.rel === 0
                    ghost: Math.abs(cardItem.rel) === 2
                    onClicked: {
                        if (cardItem.rel === 0)
                            root.activate();
                        else
                            root.currentIndex = cardItem.index;
                    }
                }
            }
        }
    }

    Item {
        id: dots
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: carousel.bottom
        height: 20

        Row {
            anchors.centerIn: parent
            spacing: 8

            Repeater {
                model: root.systemCount

                delegate: Rectangle {
                    required property int index
                    anchors.verticalCenter: parent.verticalCenter
                    width: index === root.currentIndex ? 22 : 8
                    height: 8
                    radius: 4
                    readonly property bool hasGames: root.systems[index] !== undefined && root.systems[index].gameCount > 0
                    color: index === root.currentIndex ? (hasGames ? Theme.retroAccent : Theme.retroQuiet)
                         : hasGames ? Qt.alpha(Theme.retroAccent, 0.5) : Theme.retroDim
                }
            }
        }
    }

    Item {
        id: continueArea
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: dots.bottom
        anchors.bottom: hintBar.top

        Rectangle {
            objectName: "noCoresCard"
            visible: root.noCores
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            anchors.topMargin: 8
            height: 56
            radius: 14
            color: Theme.retroPanel

            MouseArea {
                anchors.fill: parent
                onClicked: root.emulatorsRequested()
            }

            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                Text {
                    width: parent.width
                    text: qsTr("Henüz emülatör kurulu değil")
                    elide: Text.ElideRight
                    color: Theme.retroText
                    font { family: Theme.sans; pixelSize: 14; weight: Font.DemiBold }
                }

                Text {
                    width: parent.width
                    text: qsTr("Listeden seçip kurmak için A'ya basın")
                    elide: Text.ElideRight
                    color: Theme.retroQuiet
                    font { family: Theme.sans; pixelSize: 12 }
                }
            }
        }

        Rectangle {
            id: continueCard
            objectName: "continueCard"
            visible: root.hasContinue && !root.noCores
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            anchors.topMargin: 8
            height: 56
            radius: 14
            color: Theme.retroPanel

            MouseArea {
                anchors.fill: parent
                onClicked: root.resume()
            }

            Row {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 12

                Rectangle {
                    width: 40
                    height: 40
                    radius: 8
                    color: Theme.retroTeal
                    anchors.verticalCenter: parent.verticalCenter

                    MenuIcon {
                        anchors.centerIn: parent
                        name: "play"
                        color: Theme.retroTealText
                    }
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - 40 - 12 - 12 - selectChip.width
                    spacing: 2

                    Text {
                        width: parent.width
                        text: qsTr("Devam et: %1").arg(root.hasContinue ? root.cont.title : "")
                        elide: Text.ElideRight
                        color: Theme.retroText
                        font {
                            family: Theme.sans
                            pixelSize: 14
                            weight: Font.DemiBold
                        }
                    }

                    Text {
                        width: parent.width
                        text: root.hasContinue
                            ? qsTr("%1 · otomatik kayıt %2").arg(root.cont.systemName).arg(root.relativeTime(root.cont.autoTime))
                            : ""
                        elide: Text.ElideRight
                        color: Theme.retroQuiet
                        font {
                            family: Theme.sans
                            pixelSize: 12
                        }
                    }
                }

                Rectangle {
                    id: selectChip
                    anchors.verticalCenter: parent.verticalCenter
                    radius: 9
                    color: Theme.retroChip
                    implicitWidth: selectLabel.implicitWidth + 14
                    implicitHeight: selectLabel.implicitHeight + 2

                    Text {
                        id: selectLabel
                        anchors.centerIn: parent
                        text: "SELECT"
                        color: Theme.retroText
                        font {
                            family: Theme.sans
                            pixelSize: 10
                            bold: true
                        }
                    }
                }
            }
        }
    }

    ConsoleHintBar {
        id: hintBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.retroHintBarHeight

        ConsoleKeyHint { key: "◀▶"; label: qsTr("Sistem") }
        ConsoleKeyHint { key: "A"; label: root.noCores ? qsTr("Emülatör kur") : qsTr("Aç"); accent: true }
        ConsoleKeyHint { key: "X"; label: qsTr("Emülatörler"); visible: !root.noCores }
        trailing: ConsoleKeyHint { key: "B"; label: qsTr("Çık") }
    }
}
