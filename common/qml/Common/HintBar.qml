import QtQuick
import Konsolos.Common

// The bottom key hint bar. Holds KeyHint items; "trailing" ones go to the right.
Rectangle {
    id: root
    default property alias hints: leading.data
    property alias trailing: trailingRow.data

    property bool showDivider: true
    property color barColor: Theme.bar
    property int barHeight: Theme.hintBarHeight
    property int sideMargin: 12

    height: root.barHeight
    color: root.barColor

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.divider
        visible: root.showDivider
    }

    Row {
        id: leading
        anchors { left: parent.left; leftMargin: root.sideMargin; verticalCenter: parent.verticalCenter }
        spacing: 16
    }
    Row {
        id: trailingRow
        anchors { right: parent.right; rightMargin: root.sideMargin; verticalCenter: parent.verticalCenter }
        spacing: 16
    }
}
