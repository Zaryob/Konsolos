import QtQuick
import Konsolos.Common

// Asked before a game starts while the sound goes to a Bluetooth headset: the sound comes late.
FocusScope {
    id: root

    property string headsetName: ""
    property int delayMs: 0        // 0: not known
    property var game: ({})
    property bool resumeAuto: false
    property bool remember: true

    readonly property int shownDelay: root.delayMs > 0 ? root.delayMs : 200

    // choice: "headset", "speaker" or "" when the game is not started
    signal decided(var game, bool resumeAuto, string choice, bool remember)

    visible: false

    function open(game, resumeAuto) {
        root.game = game;
        root.resumeAuto = resumeAuto;
        root.remember = true;
        root.visible = true;
        root.forceActiveFocus();
    }

    function decide(choice) {
        root.visible = false;
        root.decided(root.game, root.resumeAuto, choice, root.remember);
    }

    Keys.onPressed: (event) => {
        const button = app.buttonForKey(event.nativeScanCode);
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || button === "A")
            root.decide("headset");
        else if (button === "X" || event.key === Qt.Key_X)
            root.decide("speaker");
        else if (button === "Y" || event.key === Qt.Key_Y)
            root.remember = !root.remember;
        else if (event.key === Qt.Key_Escape || button === "B")
            root.decide("");
        event.accepted = true;
    }

    component KeyDot: Rectangle {
        property string key
        property color letterColor: Theme.retroText
        anchors.verticalCenter: parent.verticalCenter
        width: 20; height: 20; radius: 10
        Text {
            anchors.centerIn: parent
            text: parent.key
            color: parent.letterColor
            font { family: Theme.sans; pixelSize: 11; bold: true }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim
        MouseArea { anchors.fill: parent }
    }

    Rectangle {
        anchors.centerIn: parent
        width: 440
        height: content.implicitHeight + 34
        radius: 16
        color: Theme.retroBar
        border { width: 1; color: Theme.retroChip }

        Column {
            id: content
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 17 }
            spacing: 13

            Row {
                spacing: 12
                Rectangle {
                    width: 38; height: 38; radius: 10
                    color: Theme.retroChip
                    KIcon { anchors.centerIn: parent; name: "audio"; size: 20; color: Theme.retroAccentSoft }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Text {
                        text: qsTr("Ses biraz geç gelecek")
                        color: Theme.retroText
                        font { family: Theme.display; pixelSize: 18; bold: true }
                    }
                    Text {
                        width: 350
                        elide: Text.ElideRight
                        text: qsTr("%1 bağlı · %2").arg(root.headsetName).arg(root.game.title || "")
                        color: Theme.retroSoft
                        font { family: Theme.sans; pixelSize: 12 }
                    }
                }
            }

            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("Bluetooth sesi görüntünün gerisinde kalır. Yarış ve ritim oyunlarında fark edilir, menüde ve sıra tabanlı oyunlarda edilmez.")
                color: Theme.retroText
                lineHeight: 1.15
                font { family: Theme.sans; pixelSize: 13 }
            }

            // The gap between picture and sound, drawn to scale: the full line is 300 ms.
            Rectangle {
                width: parent.width
                height: 62
                radius: 10
                color: Theme.retroBg
                Text { x: 12; y: 10; text: qsTr("Görüntü"); color: Theme.retroSoft; font { family: Theme.sans; pixelSize: 11 } }
                Text { x: 12; y: 28; text: qsTr("Ses"); color: Theme.retroSoft; font { family: Theme.sans; pixelSize: 11 } }
                Rectangle { x: 80; y: 13; width: 10; height: 8; radius: 2; color: Theme.retroText }
                Rectangle {
                    id: line
                    x: 80; y: 34
                    width: 220 * Math.min(1, root.shownDelay / 300)
                    height: 2
                    color: Theme.retroAccentSoft
                }
                Rectangle { anchors.verticalCenter: line.verticalCenter; x: line.x + line.width; width: 10; height: 8; radius: 2; color: Theme.retroAccentSoft }
                Text {
                    anchors { right: parent.right; rightMargin: 12; bottom: parent.bottom; bottomMargin: 7 }
                    text: root.delayMs > 0 ? qsTr("≈ %1 ms geride").arg(root.delayMs) : qsTr("≈ 200 ms geride (tahmin)")
                    color: Theme.retroAccentSoft
                    font { family: Theme.sans; pixelSize: 11; bold: true }
                }
            }

            Row {
                spacing: 8
                Rectangle {
                    width: 199; height: 44; radius: 12
                    color: Theme.retroAccentLight
                    Row {
                        anchors.centerIn: parent
                        spacing: 8
                        KeyDot { key: "A"; color: Theme.retroAccentText; letterColor: Theme.retroAccentLight }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Kulaklıkla oyna")
                            color: Theme.retroAccentText
                            font { family: Theme.sans; pixelSize: 14; bold: true }
                        }
                    }
                    MouseArea { anchors.fill: parent; onClicked: root.decide("headset") }
                }
                Rectangle {
                    width: 199; height: 44; radius: 12
                    color: Theme.retroChip
                    Row {
                        anchors.centerIn: parent
                        spacing: 8
                        KeyDot { key: "X"; color: Theme.retroBg }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Hoparlöre geç")
                            color: Theme.retroText
                            font { family: Theme.sans; pixelSize: 14; bold: true }
                        }
                    }
                    MouseArea { anchors.fill: parent; onClicked: root.decide("speaker") }
                }
            }

            Item {
                width: parent.width
                height: 20
                Row {
                    spacing: 8
                    KeyDot { key: "Y"; color: Theme.retroBg }
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16; height: 16; radius: 4
                        color: root.remember ? Theme.retroAccentLight : "transparent"
                        border { width: root.remember ? 0 : 1; color: Theme.retroSoft }
                        Text {
                            anchors.centerIn: parent
                            visible: root.remember
                            text: "✓"
                            color: Theme.retroAccentText
                            font { pixelSize: 11; bold: true }
                        }
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Bu oyun için hatırla")
                        color: Theme.retroText
                        font { family: Theme.sans; pixelSize: 12 }
                    }
                    TapHandler { margin: 8; onTapped: root.remember = !root.remember }
                }
                Row {
                    anchors.right: parent.right
                    spacing: 8
                    KeyDot { key: "B"; color: Theme.retroBg }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Geri")
                        color: Theme.retroSoft
                        font { family: Theme.sans; pixelSize: 12 }
                    }
                    TapHandler { margin: 8; onTapped: root.decide("") }
                }
            }
        }
    }
}
