import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// Key bar: frequently used keys. The buttons take no focus.
Rectangle {
    id: root
    property var session: null
    signal hideRequested()
    signal focusRequested()

    implicitHeight: 42
    color: Theme.bar

    function send(name) {
        if (root.session)
            root.session.sendSpecial(name)
        root.focusRequested()
    }

    function toggleCtrl() {
        if (root.session)
            root.session.stickyCtrl = !root.session.stickyCtrl
        root.focusRequested()
    }

    function toggleAlt() {
        if (root.session)
            root.session.stickyAlt = !root.session.stickyAlt
        root.focusRequested()
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.divider
    }

    Row {
        anchors {
            left: parent.left; leftMargin: 6
            right: parent.right; rightMargin: 6
            verticalCenter: parent.verticalCenter
        }
        spacing: 4

        BarButton { text: "Esc"; onClicked: root.send("Esc") }
        BarButton { text: "Tab"; onClicked: root.send("Tab") }
        BarButton {
            text: "Ctrl"
            active: root.session !== null && root.session.stickyCtrl
            onClicked: root.toggleCtrl()
        }
        BarButton {
            text: "Alt"
            active: root.session !== null && root.session.stickyAlt
            onClicked: root.toggleAlt()
        }
        BarButton { text: "←"; onClicked: root.send("Left") }
        BarButton { text: "↓"; onClicked: root.send("Down") }
        BarButton { text: "↑"; onClicked: root.send("Up") }
        BarButton { text: "→"; onClicked: root.send("Right") }
        BarButton { text: "|"; onClicked: root.send("|") }
        BarButton { text: "~"; onClicked: root.send("~") }
        BarButton { text: "/"; onClicked: root.send("/") }
        BarButton { text: "-"; onClicked: root.send("-") }
        BarButton {
            keyboardGlyph: true
            onClicked: root.hideRequested()
        }
    }
}
