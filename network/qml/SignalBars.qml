import QtQuick
import Konsolos.Network
import Konsolos.Common

// Signal meter with four bars; "bars" is the number of filled ones.
Item {
    id: root

    property int bars: 0
    property color color: Theme.appColor("network")
    property color offColor: Theme.keycap

    implicitWidth: 18
    implicitHeight: 13

    Row {
        anchors.bottom: parent.bottom
        spacing: 2

        Repeater {
            model: 4
            delegate: Item {
                required property int index

                width: 3
                height: 13

                Rectangle {
                    width: 3
                    height: 4 + index * 3
                    radius: 1
                    anchors.bottom: parent.bottom
                    color: index < root.bars ? root.color : root.offColor
                }
            }
        }
    }
}
