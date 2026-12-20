// Oyun içi hızlı menü (tasarım: "Oyun içi hızlı menü", 640x480).
// Sol panel + karartma; renkler ortak PT35 konsol temasından.
import QtQuick
import QtQuick.Layouts
import PT35

FocusScope {
    id: overlay
    property string title
    property int fastForward: 1
    property int slot: 1

    signal resumeRequested()
    signal saveRequested(int slot)
    signal loadRequested(int slot)
    signal fastForwardToggled()
    signal quitRequested()

    readonly property color panel: Theme.retroPanel
    readonly property color accent: Theme.retroAccent
    readonly property color ink: Theme.retroText
    readonly property color quiet: Theme.retroQuiet

    onVisibleChanged: if (visible) { list.currentIndex = 0; list.forceActiveFocus() }

    Rectangle { anchors.fill: parent; color: Theme.retroScrim }

    Rectangle {
        width: 262
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        color: overlay.panel

        ColumnLayout {
            anchors { fill: parent; margins: 12; topMargin: 14 }
            spacing: 4

            Text { text: overlay.title; color: overlay.ink; font.pixelSize: 19; font.bold: true; Layout.leftMargin: 4 }
            Text { text: "Duraklatıldı"; color: overlay.quiet; font.pixelSize: 12; Layout.leftMargin: 4; Layout.bottomMargin: 8 }

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 4
                interactive: false
                keyNavigationWraps: true
                model: [
                    { label: "Devam et",        act: "resume" },
                    { label: "Durumu kaydet",   act: "save" },
                    { label: "Durumu yükle",    act: "load" },
                    { label: "Hızlı ileri",     act: "ff" },
                    { label: "Kaydet ve çık",   act: "quit" }
                ]
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    height: 44
                    radius: 10
                    color: ListView.isCurrentItem ? overlay.accent : "transparent"
                    Text {
                        anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                        text: modelData.label
                        font.pixelSize: 14
                        font.bold: parent.ListView.isCurrentItem
                        color: parent.ListView.isCurrentItem ? Theme.retroAccentText : overlay.ink
                    }
                    Text {
                        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        font.pixelSize: 12
                        color: parent.ListView.isCurrentItem ? Theme.retroAccentText : overlay.quiet
                        text: modelData.act === "save" || modelData.act === "load" ? "◀ yuva " + overlay.slot + " ▶"
                            : modelData.act === "ff" ? overlay.fastForward + "×" : ""
                    }
                    TapHandler { onTapped: { list.currentIndex = index; overlay.activate(modelData.act) } }
                }
                // Ok tuşları ve Enter; B (Escape eşlemesi) devam
                Keys.onLeftPressed: overlay.slot = Math.max(1, overlay.slot - 1)
                Keys.onRightPressed: overlay.slot = Math.min(3, overlay.slot + 1)
                Keys.onReturnPressed: overlay.activate(model[currentIndex].act)
                Keys.onEscapePressed: overlay.resumeRequested()
            }
        }
    }

    function activate(act) {
        if (act === "resume") resumeRequested()
        else if (act === "save") saveRequested(slot)
        else if (act === "load") loadRequested(slot)
        else if (act === "ff") fastForwardToggled()
        else if (act === "quit") quitRequested()
    }
}
