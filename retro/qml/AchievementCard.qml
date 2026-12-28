import QtQuick
import Konsolos.Common

// Says that an achievement was earned; several wait for each other.
Rectangle {
    id: card
    objectName: "achievementCard"

    property var waiting: []
    property var shown: null

    function add(achievement) {
        waiting = waiting.concat([achievement]);
        if (!shown)
            next();
    }

    function next() {
        shown = waiting.length > 0 ? waiting[0] : null;
        waiting = waiting.slice(1);
        if (shown)
            timer.restart();
    }

    visible: shown !== null
    width: Math.min(parent.width - 40, Math.max(title.implicitWidth, line.implicitWidth) + 84)
    height: 60
    radius: 12
    color: Theme.retroPanel
    border.width: 2
    border.color: Theme.retroAccent

    Rectangle {
        id: badge
        x: 10
        anchors.verticalCenter: parent.verticalCenter
        width: 40
        height: 40
        radius: 6
        color: Theme.retroChip

        Image {
            anchors.fill: parent
            source: card.shown ? card.shown.badge : ""
            sourceSize: Qt.size(80, 80)
            asynchronous: true
        }
    }
    Column {
        anchors {
            left: badge.right
            leftMargin: 12
            right: parent.right
            rightMargin: 14
            verticalCenter: parent.verticalCenter
        }
        spacing: 2

        Text {
            id: title
            width: parent.width
            text: card.shown ? card.shown.title : ""
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Theme.retroText
            font {
                family: Theme.sans
                pixelSize: 15
                bold: true
            }
        }
        Text {
            id: line
            width: parent.width
            text: card.shown ? qsTr("Başarım kazanıldı · %n puan", "", card.shown.points) : ""
            elide: Text.ElideRight
            color: Theme.retroAccentSoft
            font {
                family: Theme.sans
                pixelSize: 12
            }
        }
    }

    Timer {
        id: timer
        interval: 5000
        onTriggered: card.next()
    }
}
