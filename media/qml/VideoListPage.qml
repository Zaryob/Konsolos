import QtQuick
import Konsolos.Media

// Video files in ~/Videos. A opens the player.
FocusScope {
    id: root

    property var videos: []
    signal openVideo(string path)

    function refresh() { root.videos = MediaStatus.listVideos(MediaStatus.videosFolder()) }

    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_Up: list.decrementCurrentIndex(); break
        case Qt.Key_Down: list.incrementCurrentIndex(); break
        case Qt.Key_A:
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (list.currentIndex >= 0) root.openVideo(root.videos[list.currentIndex].path)
            break
        default:
            return false
        }
        event.accepted = true
        return true
    }

    Keys.onPressed: (event) => root.handleKey(event)
    onVisibleChanged: if (visible) refresh()
    Component.onCompleted: refresh()

    Rectangle { anchors.fill: parent; color: Vfd.glass }

    Text {
        anchors.centerIn: parent
        visible: list.count === 0
        width: parent.width - 80
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: qsTr("Video yok. Dosyaları %1 klasörüne kopyala.").arg(MediaStatus.videosFolder())
        color: Vfd.dim
        font { family: Vfd.mono; pixelSize: 12 }
    }

    ListView {
        id: list
        anchors { fill: parent; margins: 8 }
        clip: true
        spacing: 4
        model: root.videos
        currentIndex: count > 0 ? 0 : -1
        delegate: Rectangle {
            id: row
            required property var modelData
            required property int index
            readonly property bool sel: ListView.isCurrentItem
            width: ListView.view.width
            height: 42
            radius: 6
            color: sel ? Qt.rgba(94 / 255, 242 / 255, 214 / 255, 0.08) : "transparent"
            border.color: sel ? Vfd.lit : "transparent"
            Text {
                id: num
                anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                text: String(row.index + 1).padStart(3, "0")
                color: Vfd.amber
                font { family: Vfd.mono; pixelSize: 14; weight: Font.Bold }
            }
            Text {
                anchors { left: num.right; leftMargin: 12; right: size.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                text: row.modelData.name
                elide: Text.ElideMiddle
                color: row.sel ? Vfd.lit : "#D8F7F1"
                font { family: Vfd.mono; pixelSize: 13; weight: Font.Bold }
            }
            Text {
                id: size
                anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                text: (row.modelData.size / 1048576).toFixed(1) + " MB"
                color: Vfd.dim
                font { family: Vfd.mono; pixelSize: 11 }
            }
            TapHandler { onTapped: { list.currentIndex = row.index; root.openVideo(row.modelData.path) } }
        }
    }
}
