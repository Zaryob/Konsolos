import QtQuick
import Konsolos.Common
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

    Text {
        anchors.centerIn: parent
        visible: list.count === 0
        width: parent.width - 80
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: qsTr("Video yok. Dosyaları %1 klasörüne kopyala.").arg(MediaStatus.videosFolder())
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 12 }
    }

    Text {
        id: heading
        anchors { left: parent.left; top: parent.top; leftMargin: 12; topMargin: 12 }
        visible: list.count > 0
        text: qsTr("VİDEOLAR · %1").arg(list.count)
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.5 }
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: heading.bottom; bottom: parent.bottom; margins: 8; topMargin: 5 }
        clip: true
        spacing: 2
        model: root.videos
        currentIndex: count > 0 ? 0 : -1
        delegate: KListRow {
            required property var modelData
            required property int index
            width: ListView.view.width
            kind: "media"
            rowHeight: 40
            selected: ListView.isCurrentItem
            title: modelData.name
            rightText: qsTr("%1 MB").arg(Number(modelData.size / 1048576).toLocaleString(Qt.locale(), "f", 1))
            onClicked: { list.currentIndex = index; root.openVideo(modelData.path) }
        }
    }
}
