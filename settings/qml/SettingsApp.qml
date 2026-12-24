import QtQuick
import Konsolos.Common

// Settings: how the device looks and sounds. What it is doing is in the System app.
FocusScope {
    id: root

    property bool active: false
    property int section: 0
    readonly property var pages: [themePage, screenPage, soundPage]
    readonly property string statusText: qsTr("ekran, ses, tema")

    readonly property var hints: (root.section === 0
        ? [{ "key": "✛", "label": qsTr("Seç") }, { "key": "A", "label": qsTr("Uygula") }]
        : root.pages[root.section].hints).concat([
            { "key": "L/R", "label": qsTr("Bölüm") },
            { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
        ])

    function setSection(index) {
        root.section = (index + root.pages.length) % root.pages.length
        root.restoreFocus()
    }
    function prevSection() { root.setSection(root.section - 1) }
    function nextSection() { root.setSection(root.section + 1) }
    function back() { return false }
    function restoreFocus() { root.pages[root.section].focusList() }

    onActiveChanged: if (root.active) root.restoreFocus()

    Rectangle { anchors.fill: parent; color: Theme.bg }

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "settings"
        title: qsTr("Ayarlar")
        icon: "sliders"
        tabs: [{ "title": qsTr("Görünüm") }, { "title": qsTr("Ekran") }, { "title": qsTr("Ses") }]
        currentTab: root.section
        onTabClicked: (index) => root.setSection(index)
    }

    Item {
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }

        ThemePage {
            id: themePage
            anchors.fill: parent
            visible: root.section === 0
            shown: visible && root.active
            onMessage: (text, severity) => toast.show(text, severity)
        }
        ScreenPage {
            id: screenPage
            anchors.fill: parent
            visible: root.section === 1
        }
        SoundPage {
            id: soundPage
            anchors.fill: parent
            visible: root.section === 2
            shown: visible && root.active
        }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
        exits: true
    }

    KToast {
        id: toast
        z: 10
        anchors { horizontalCenter: parent.horizontalCenter; bottom: hintBar.top; bottomMargin: 8 }
    }
}
