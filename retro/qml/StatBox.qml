import QtQuick
import Konsolos.Common

// Ayrıntı panelindeki küçük istatistik kutusu.
Rectangle {
    id: box

    property string label: ""
    property string value: ""

    radius: 8
    color: Theme.retroBg
    implicitHeight: content.implicitHeight + 12

    Column {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        anchors.topMargin: 6
        spacing: 2

        Text {
            width: parent.width
            text: box.label
            elide: Text.ElideRight
            color: Theme.retroQuiet
            font {
                family: Theme.sans
                pixelSize: 12
            }
        }

        Text {
            width: parent.width
            text: box.value
            elide: Text.ElideRight
            color: Theme.retroText
            font {
                family: Theme.sans
                pixelSize: 12
                weight: Font.DemiBold
            }
        }
    }
}
