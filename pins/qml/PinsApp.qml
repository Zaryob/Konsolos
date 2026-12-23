import QtQuick
import Konsolos.Common
import Konsolos.Pins

// The GPIO panel ("Pinler" in the UI): live header state, I2C scan, PWM
// state. Leaving the panel gives every pin back as an input.
FocusScope {
    id: root

    property bool active: false
    property int section: 0

    readonly property var tabs: [
        { "title": qsTr("Başlık") },
        { "title": qsTr("Veri yolu ve PWM") }
    ]
    readonly property var hints: root.section === 0 ? [
        { "key": "✛", "label": qsTr("Pin") },
        { "key": "A", "label": pinBoard.selected.output ? qsTr("Değiştir") : qsTr("İzle") },
        { "key": "Y", "label": qsTr("Yön") },
        { "key": "X", "label": qsTr("Çekme") },
        { "key": "L/R", "label": qsTr("Bölüm") },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ] : [
        { "key": "Y", "label": qsTr("Tara") },
        { "key": "L/R", "label": qsTr("Bölüm") },
        { "key": "SELECT", "label": qsTr("Geçiş"), "trailing": true }
    ]
    readonly property string statusText: pinBoard.watchedCount > 0 ? qsTr("%n pin izleniyor", "", pinBoard.watchedCount)
                                                                 : pinBoard.chipName

    function setSection(i) {
        root.section = (i + tabs.length) % tabs.length
        restoreFocus()
    }
    function prevSection() { setSection(section - 1) }
    function nextSection() { setSection(section + 1) }
    function openMenu() { pinBoard.refresh() }
    function back() {
        if (headerPage.confirmOutput) {
            headerPage.confirmOutput = false
            return true
        }
        return false
    }
    function restoreFocus() {
        if (root.section === 0) headerPage.forceActiveFocus()
        else busPage.forceActiveFocus()
    }

    onActiveChanged: if (active) restoreFocus()
    onActiveFocusChanged: if (activeFocus) restoreFocus()

    PinBoard {
        id: pinBoard
        active: root.active
    }
    I2cScanner { id: i2cBus }

    Rectangle { anchors.fill: parent; color: Theme.bg }

    KAppHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        kind: "pins"
        title: qsTr("Pinler")
        icon: "chip"
        tabs: root.tabs
        currentTab: root.section
        trailing: [
            Text {
                text: pinBoard.available ? pinBoard.chipName : qsTr("GPIO çipi yok")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        ]
    }

    HeaderPage {
        id: headerPage
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        visible: root.section === 0
        focus: root.section === 0
        board: pinBoard
    }

    BusPage {
        id: busPage
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        visible: root.section === 1
        focus: root.section === 1
        scanner: i2cBus
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints
        exits: !headerPage.confirmOutput
    }
}
