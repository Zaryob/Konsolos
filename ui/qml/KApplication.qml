import QtQuick
import QtQuick.Controls.Basic
import Konsolos.Common
import Konsolos.UI

// Root of a community app: header with tabs, a page stack, the hint bar.
// L/R switch tabs, B goes back (page stack first, then backHandler),
// START opens the menu.
//
//   KApplication {
//       title: "Weather"; tabs: ["Today", "Week"]
//       initialPage: KPage { … }
//   }
FocusScope {
    id: root

    property string title: KApp.name
    property string icon: ""
    property color accent: KApp.accent.length > 0 ? KApp.accent : Theme.accent
    property var tabs: []
    property int currentTab: 0
    property var hints: []
    property alias initialPage: stack.initialItem
    // Return true to keep the B key (for example to close something).
    property var backHandler: null
    readonly property int depth: stack.depth

    signal menuRequested()

    function push(page, properties) { return stack.push(page, properties || {}) }
    function pop() { if (stack.depth > 1) stack.pop() }
    function back() {
        if (stack.depth > 1) { stack.pop(); return true }
        return typeof root.backHandler === "function" ? root.backHandler() === true : false
    }

    focus: true
    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_L && root.tabs.length > 1) {
            root.currentTab = (root.currentTab + root.tabs.length - 1) % root.tabs.length
        } else if (event.key === Qt.Key_R && root.tabs.length > 1) {
            root.currentTab = (root.currentTab + 1) % root.tabs.length
        } else if (event.key === Qt.Key_B || event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
            if (!root.back()) Qt.quit()
        } else if (event.key === Qt.Key_Pause || event.key === Qt.Key_Menu) {
            root.menuRequested()
        } else {
            return
        }
        event.accepted = true
    }

    Rectangle { anchors.fill: parent; color: Theme.bg }

    Rectangle {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 40
        color: Theme.bar
        Rectangle { width: 4; height: 22; radius: 2; color: root.accent
                    anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter } }
        Row {
            anchors { left: parent.left; leftMargin: 22; verticalCenter: parent.verticalCenter }
            spacing: 10
            Text {
                text: root.title
                color: Theme.text
                font { family: Theme.mono; pixelSize: 15; weight: Font.Bold }
                anchors.verticalCenter: parent.verticalCenter
            }
            KTabs {
                anchors.verticalCenter: parent.verticalCenter
                model: root.tabs
                current: root.currentTab
                accent: root.accent
                onSelected: (i) => root.currentTab = i
            }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.divider }
    }

    StackView {
        id: stack
        // The page gets the keys it does not hand back (A, X, arrows…).
        focus: true
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: hintBar.top }
        clip: true
        pushEnter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 } }
        pushExit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 120 } }
        popEnter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 } }
        popExit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 120 } }
    }

    KHintBar {
        id: hintBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        model: root.hints.concat([
            { "key": "B", "label": stack.depth > 1 ? qsTr("Geri") : qsTr("Kapat"), "trailing": true }
        ])
    }
}
