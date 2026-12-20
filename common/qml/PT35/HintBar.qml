import QtQuick
import PT35

// Alt tuş ipucu çubuğu. İçine KeyHint öğeleri konur; "trailing" sağa yaslanır.
Rectangle {
    id: root
    default property alias hints: leading.data
    property alias trailing: trailingRow.data

    height: Theme.hintBarHeight
    color: Theme.bar

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.divider
    }

    Row {
        id: leading
        anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
        spacing: 16
    }
    Row {
        id: trailingRow
        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
        spacing: 16
    }
}
