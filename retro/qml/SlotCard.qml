import QtQuick
import QtQuick.Shapes
import Konsolos.Common

// Kayıt yuvası kartı: küçük resim ya da kesikli boş çerçeve + alt yazı.
Rectangle {
    id: card

    property int slot: 1
    property bool hasState: false
    property url thumbnail
    property string when: ""
    property bool mismatch: false
    property bool selected: false

    //: Kayıt yuvası kartı alt yazısı: yuva numarası ve durumu
    readonly property string caption: !hasState
        ? qsTr("Yuva %1 · boş").arg(slot)
        : mismatch
            ? qsTr("Yuva %1 · uyumsuz").arg(slot)
            : when.length > 0
                ? qsTr("Yuva %1 · %2").arg(slot).arg(when)
                : qsTr("Yuva %1").arg(slot)

    radius: 10
    color: Theme.retroPanel
    height: 6 + 62 + 4 + captionText.implicitHeight + 6

    // Seçili yuva: 2 px mercan çerçeve (kartın dışına taşar)
    Rectangle {
        anchors.fill: parent
        anchors.margins: -2
        radius: 12
        color: "transparent"
        border.width: 2
        border.color: Theme.retroAccent
        visible: card.selected
    }

    Column {
        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            margins: 6
        }
        spacing: 4

        Item {
            id: thumb
            width: parent.width
            height: 62

            Rectangle {
                anchors.fill: parent
                radius: 6
                color: Theme.retroThumb
                visible: card.hasState && !shot.visible
            }

            Image {
                id: shot
                anchors.fill: parent
                source: card.thumbnail
                visible: card.hasState && card.thumbnail.toString().length > 0
                fillMode: Image.PreserveAspectCrop
                sourceSize.width: 160
                sourceSize.height: 120
                asynchronous: true
                cache: false
            }

            Shape {
                anchors.fill: parent
                antialiasing: true
                visible: !card.hasState
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: Theme.retroDim
                    strokeWidth: 1
                    strokeStyle: ShapePath.DashLine
                    capStyle: ShapePath.FlatCap
                    dashPattern: [3, 3]
                    startX: 6
                    startY: 0.5
                    PathLine { x: thumb.width - 6; y: 0.5 }
                    PathArc {
                        x: thumb.width - 0.5; y: 6
                        radiusX: 6; radiusY: 6
                        useLargeArc: false
                        direction: PathArc.Clockwise
                    }
                    PathLine { x: thumb.width - 0.5; y: thumb.height - 6 }
                    PathArc {
                        x: thumb.width - 6; y: thumb.height - 0.5
                        radiusX: 6; radiusY: 6
                        useLargeArc: false
                        direction: PathArc.Clockwise
                    }
                    PathLine { x: 6; y: thumb.height - 0.5 }
                    PathArc {
                        x: 0.5; y: thumb.height - 6
                        radiusX: 6; radiusY: 6
                        useLargeArc: false
                        direction: PathArc.Clockwise
                    }
                    PathLine { x: 0.5; y: 6 }
                    PathArc {
                        x: 6; y: 0.5
                        radiusX: 6; radiusY: 6
                        useLargeArc: false
                        direction: PathArc.Clockwise
                    }
                }
            }
        }

        Text {
            id: captionText
            width: parent.width
            text: card.caption
            elide: Text.ElideRight
            color: !card.hasState ? Theme.retroQuiet
                 : card.mismatch ? Theme.retroExit
                 : card.selected ? Theme.retroText
                 : Theme.retroSoft
            font {
                family: Theme.sans
                pixelSize: 11
                weight: card.selected ? Font.DemiBold : Font.Normal
            }
        }
    }
}
