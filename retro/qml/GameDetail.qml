import QtQuick
import Konsolos.Common

// Oyun ayrıntı paneli: kapak, başlık, istatistikler ve eylemler.
Rectangle {
    id: panel

    property var game: null
    property string errorText: ""

    signal playRequested()
    signal favoriteRequested()

    radius: 16
    color: Theme.retroPanel

    readonly property bool favorite: game !== null && game !== undefined && game.favorite === true
    readonly property string gameTitle: game ? game.title : ""
    readonly property string systemName: game ? game.systemName : ""
    readonly property string coreName: game ? game.coreName : ""
    readonly property string coverSource: game && game.cover ? String(game.cover) : ""
    readonly property var missingBios: game && game.missingBios ? game.missingBios : []
    readonly property string biosText: missingBios.length > 0
        ? qsTr(" · BIOS eksik: %1").arg(missingBios.join(", ")) : ""
    readonly property string durationText: panel.formatDuration(game ? game.playSeconds : 0)
    readonly property string stateText: {
        const count = game && game.stateCount !== undefined ? game.stateCount : 0;
        return count > 0 ? qsTr("%n durum", "", count) : qsTr("—");
    }
    readonly property string coreText: coreName.length > 0 ? coreName : qsTr("—")

    function formatDuration(seconds) {
        if (!seconds || seconds <= 0)
            return qsTr("—");
        const minutes = Math.floor(seconds / 60);
        if (minutes < 60)
            return qsTr("%n dk", "", minutes);
        const hours = Math.floor(minutes / 60);
        const rest = minutes % 60;
        return rest > 0
            ? qsTr("%n sa", "", hours) + " " + qsTr("%n dk", "", rest)
            : qsTr("%n sa", "", hours);
    }

    Column {
        id: info
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 12
        spacing: 10

        Rectangle {
            id: coverBox
            width: parent.width
            height: 128
            radius: 10
            color: Theme.retroThumb
            clip: true

            Image {
                anchors.fill: parent
                source: panel.coverSource
                fillMode: Image.PreserveAspectCrop
                sourceSize.width: 260
                sourceSize.height: 128
                asynchronous: true
                cache: false
            }
        }

        Column {
            width: parent.width
            spacing: 2

            Text {
                width: parent.width
                text: panel.gameTitle
                elide: Text.ElideRight
                color: Theme.retroText
                font {
                    family: Theme.display
                    pixelSize: 20
                    bold: true
                }
            }

            Item {
                width: parent.width
                height: 16

                Text {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: panel.errorText.length > 0
                    text: panel.errorText
                    elide: Text.ElideRight
                    color: Theme.retroExit
                    font {
                        family: Theme.sans
                        pixelSize: 12
                    }
                }

                Row {
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    visible: panel.errorText.length === 0
                    spacing: 0

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: panel.systemName
                        color: Theme.retroQuiet
                        font {
                            family: Theme.sans
                            pixelSize: 12
                        }
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: text.length > 0
                        text: panel.biosText
                        color: Theme.retroExit
                        font {
                            family: Theme.sans
                            pixelSize: 12
                        }
                    }
                }
            }
        }

        Row {
            width: parent.width
            spacing: 6

            StatBox {
                width: (parent.width - 12) / 3
                label: qsTr("Süre")
                value: panel.durationText
            }
            StatBox {
                width: (parent.width - 12) / 3
                label: qsTr("Kayıt")
                value: panel.stateText
            }
            StatBox {
                width: (parent.width - 12) / 3
                label: qsTr("Çekirdek")
                value: panel.coreText
            }
        }
    }

    Row {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.bottomMargin: 12
        spacing: 8

        Rectangle {
            id: playButton
            width: parent.width - 60
            height: 52
            radius: 12
            color: Theme.retroAccent

            Row {
                anchors.centerIn: parent
                spacing: 8

                MenuIcon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "play"
                    color: Theme.retroAccentText
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Oyna")
                    color: Theme.retroAccentText
                    font {
                        family: Theme.sans
                        pixelSize: 15
                        bold: true
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: panel.playRequested()
            }
        }

        Rectangle {
            width: 52
            height: 52
            radius: 12
            color: Theme.retroBg

            StarIcon {
                anchors.centerIn: parent
                size: 20
                color: Theme.retroStar
                outline: !panel.favorite
            }

            MouseArea {
                anchors.fill: parent
                onClicked: panel.favoriteRequested()
            }
        }
    }
}
