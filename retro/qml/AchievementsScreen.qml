import QtQuick
import Konsolos.Common
import KonsolosRetro

// The achievements of this game at retroachievements.org, or the form to sign in there.
FocusScope {
    id: screen
    objectName: "achievementsScreen"

    required property var session
    readonly property var info: session ? session.achievements : ({})
    readonly property bool signedIn: info.status !== "signedOut" && info.status !== "signingIn"
    property bool asked: false      // X was pressed once: signing out

    readonly property alias entries: list.model
    readonly property alias currentRow: list.currentIndex

    signal closed()

    function open() {
        asked = false;
        list.currentIndex = 0;
        list.positionViewAtBeginning();
        if (info.status === "signedOut") {
            form.open();
            form.error = info.message ?? "";
        } else {
            keys.forceActiveFocus();
        }
    }

    onInfoChanged: {
        if (!visible)
            return;
        if (signedIn && form.activeFocus) {
            form.focus = false;
            keys.forceActiveFocus();
        } else if (info.status === "signedOut") {
            const refused = form.busy;
            form.busy = false;
            form.error = info.message ?? "";
            if (refused)
                form.go(1);   // the password once more
            else if (!form.activeFocus)
                form.go(0);
        }
    }

    function statusText() {
        switch (info.status) {
        case "loading": return qsTr("Oyun aranıyor…");
        case "noGame": return qsTr("Bu oyun dosyası retroachievements.org'da yok ya da başarımı yok.");
        case "offline": return qsTr("retroachievements.org'a ulaşılamadı. Oyunu ağ varken yeniden açın.");
        }
        return "";
    }

    function signOut() {
        if (!asked) {
            asked = true;
            return;
        }
        asked = false;
        session.signOutOfAchievements();
        form.open();
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.retroPanel
        TapHandler {}
    }

    Item {
        id: keys
        anchors.fill: parent
        focus: true
        visible: screen.signedIn

        Keys.onPressed: (event) => {
            event.accepted = true;
            const b = screen.session ? screen.session.buttonForKey(event.nativeScanCode) : "";
            const last = list.count - 1;
            if (b === "X" && !event.isAutoRepeat) {
                screen.signOut();
                return;
            }
            screen.asked = false;
            if (event.key === Qt.Key_Escape || b === "B")
                screen.closed();
            else if (event.key === Qt.Key_Up || b === "UP")
                list.currentIndex = Math.max(0, list.currentIndex - 1);
            else if (event.key === Qt.Key_Down || b === "DOWN")
                list.currentIndex = Math.min(last, list.currentIndex + 1);
            else if (event.key === Qt.Key_PageUp || b === "L")
                list.currentIndex = Math.max(0, list.currentIndex - 5);
            else if (event.key === Qt.Key_PageDown || b === "R")
                list.currentIndex = Math.min(last, list.currentIndex + 5);
        }

        Text {
            id: title
            x: 24
            y: 14
            text: qsTr("Başarımlar")
            color: Theme.retroText
            font {
                family: Theme.display
                pixelSize: 19
                bold: true
            }
        }
        Text {
            objectName: "achievementsSummary"
            anchors {
                left: title.right
                leftMargin: 16
                right: parent.right
                rightMargin: 24
                baseline: title.baseline
            }
            horizontalAlignment: Text.AlignRight
            text: screen.info.status === "ready"
                  ? qsTr("%1/%2 · %3/%4 puan · %5").arg(screen.info.unlocked).arg(screen.info.total)
                        .arg(screen.info.pointsUnlocked).arg(screen.info.points).arg(screen.info.user)
                  : screen.info.user ?? ""
            color: Theme.retroAccent
            elide: Text.ElideRight
            font {
                family: Theme.sans
                pixelSize: 13
            }
        }

        Text {
            anchors {
                left: parent.left
                right: parent.right
                margins: 24
                verticalCenter: parent.verticalCenter
            }
            visible: text !== ""
            text: screen.statusText()
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: Theme.retroSoft
            font {
                family: Theme.sans
                pixelSize: 14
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
            visible: screen.info.status === "ready"
            model: visible ? screen.session.achievementList() : []
            highlightMoveDuration: 80

            delegate: Rectangle {
                id: row
                required property int index
                required property var modelData
                readonly property bool current: ListView.isCurrentItem
                readonly property color quiet: current ? Theme.retroAccentText : Theme.retroQuiet

                width: list.width
                height: 54
                radius: 10
                color: current ? Theme.retroAccent : "transparent"

                Rectangle {
                    id: badge
                    x: 8
                    anchors.verticalCenter: parent.verticalCenter
                    width: 40
                    height: 40
                    radius: 6
                    color: Theme.retroChip

                    Image {
                        anchors.fill: parent
                        source: row.modelData.badge
                        sourceSize: Qt.size(80, 80)
                        asynchronous: true
                        opacity: row.modelData.unlocked ? 1 : 0.6
                    }
                }
                Column {
                    anchors {
                        left: badge.right
                        leftMargin: 12
                        right: points.left
                        rightMargin: 10
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 2

                    Text {
                        width: parent.width
                        text: row.modelData.title
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: row.current ? Theme.retroAccentText : Theme.retroText
                        font {
                            family: Theme.sans
                            pixelSize: 14
                            bold: true
                        }
                    }
                    Text {
                        width: parent.width
                        text: row.modelData.description
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: row.quiet
                        font {
                            family: Theme.sans
                            pixelSize: 12
                        }
                    }
                }
                Column {
                    id: points
                    anchors {
                        right: parent.right
                        rightMargin: 12
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: 2

                    Text {
                        anchors.right: parent.right
                        text: qsTr("%n puan", "", row.modelData.points)
                        color: row.quiet
                        font {
                            family: Theme.sans
                            pixelSize: 12
                        }
                    }
                    Text {
                        anchors.right: parent.right
                        visible: text !== ""
                        text: row.modelData.unlocked ? qsTr("Kazanıldı") : row.modelData.progress
                        color: row.current ? Theme.retroAccentText : Theme.retroTeal
                        font {
                            family: Theme.sans
                            pixelSize: 12
                            bold: true
                        }
                    }
                }
                TapHandler {
                    onTapped: list.currentIndex = row.index
                }
            }
        }

        Text {
            id: hint
            anchors {
                left: parent.left
                leftMargin: 24
                right: parent.right
                rightMargin: 24
                bottom: parent.bottom
                bottomMargin: 14
            }
            text: screen.asked ? qsTr("Hesaptan çıkmak için X'e tekrar basın") : qsTr("▲ ▼ gez · X hesaptan çık · B geri")
            color: screen.asked ? Theme.retroAccent : Theme.retroQuiet
            font {
                family: Theme.sans
                pixelSize: 12
            }
        }
    }

    MenuForm {
        id: form
        anchors.fill: parent
        visible: !screen.signedIn
        session: screen.session
        title: qsTr("Başarımlar")
        note: qsTr("retroachievements.org hesabınızla girin. Parola yalnız oraya gönderilir, cihazda saklanmaz. Hesap sitede açılır.")
        acceptText: qsTr("Gir")
        fields: [{ label: qsTr("Kullanıcı adı") }, { label: qsTr("Parola"), password: true }]
        onAccepted: (values) => {
            if (values[0].trim() === "" || values[1] === "") {
                error = qsTr("Kullanıcı adını ve parolayı yazın");
                go(values[0].trim() === "" ? 0 : 1);
                return;
            }
            error = "";
            busy = true;
            screen.session.signInToAchievements(values[0], values[1]);
        }
        onCanceled: screen.closed()
    }
}
