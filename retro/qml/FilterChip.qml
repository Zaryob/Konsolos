import QtQuick
import Konsolos.Common

// Filter chip of a list: light background and dark text when selected.
Rectangle {
    id: chip

    property string text: ""
    property bool selected: false

    signal clicked()

    radius: 8
    color: selected ? Theme.retroText : Theme.retroPanel
    implicitWidth: label.implicitWidth + 20
    implicitHeight: label.implicitHeight + 12

    Text {
        id: label
        anchors.centerIn: parent
        text: chip.text
        color: chip.selected ? Theme.retroBg : Theme.retroSoft
        font {
            family: Theme.sans
            pixelSize: 12
            weight: Font.DemiBold
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: chip.clicked()
    }
}
