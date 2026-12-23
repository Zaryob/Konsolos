import QtQuick
import Konsolos.Common

// A picture over the whole app. ◀▶ goes to the other pictures of the folder, B closes.
FocusScope {
    id: root

    property var pictures: []        // paths
    property int index: 0
    readonly property string path: root.pictures[root.index] || ""

    signal closed(string path)

    visible: false

    function open(pictures, path) {
        root.pictures = pictures
        root.index = Math.max(0, pictures.indexOf(path))
        root.visible = true
        root.forceActiveFocus()
    }
    function close() {
        root.visible = false
        root.closed(root.path)
    }
    function step(delta) {
        const count = root.pictures.length
        if (count > 0)
            root.index = (root.index + delta + count) % count
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Left || event.key === Qt.Key_Up)
            root.step(-1)
        else if (event.key === Qt.Key_Right || event.key === Qt.Key_Down)
            root.step(1)
        else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Return)
            root.close()
        // Nothing reaches the list below.
        event.accepted = true
    }

    Rectangle { anchors.fill: parent; color: "black" }
    // With a finger: the left and right thirds step, the middle closes.
    MouseArea {
        anchors.fill: parent
        onClicked: (mouse) => {
            if (mouse.x < width / 3)
                root.step(-1)
            else if (mouse.x > width * 2 / 3)
                root.step(1)
            else
                root.close()
        }
    }

    Image {
        id: picture
        anchors { fill: parent; bottomMargin: bar.height }
        source: root.visible && root.path.length > 0 ? "file://" + encodeURI(root.path).replace(/#/g, "%23").replace(/\?/g, "%3F") : ""
        asynchronous: true
        autoTransform: true      // photos of a phone say which way is up
        // Large photos are read at the size of the screen.
        sourceSize { width: 1280; height: 960 }
        fillMode: Image.PreserveAspectFit
    }
    Text {
        anchors.centerIn: picture
        visible: picture.status === Image.Error
        text: qsTr("Bu resim açılamadı")
        color: "white"
        font { family: Theme.mono; pixelSize: 13 }
    }

    KHintBar {
        id: bar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: [
            { "key": "◀▶", "label": (root.index + 1) + "/" + root.pictures.length + " · " + root.path.split("/").pop() },
            { "key": "B", "label": qsTr("Kapat"), "trailing": true }
        ]
    }
}
