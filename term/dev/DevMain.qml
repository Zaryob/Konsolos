import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// Geliştirici koşucusu penceresi; ürün ikilisi değildir.
Window {
    id: window
    width: 640
    height: devStatusBar ? 480 : 456
    visible: true
    color: Theme.bg
    title: "konsolos-term-dev"

    StatusBar {
        id: statusBar
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: devStatusBar ? 24 : 0
        visible: devStatusBar
        title: "konsolos"
    }

    TerminalApp {
        id: app
        objectName: "terminalApp"
        anchors { left: parent.left; right: parent.right; top: statusBar.bottom; bottom: parent.bottom }
        reopenOnLastClose: false
        initialCommand: devArgs
        onAllTabsClosed: Qt.quit()
    }

    Shortcut {
        sequence: "F1"
        context: Qt.WindowShortcut
        onActivated: app.openMenu()
    }
    Shortcut {
        sequence: "Pause"
        context: Qt.WindowShortcut
        onActivated: app.openMenu()
    }
    Shortcut {
        sequence: "Alt+Left"
        context: Qt.WindowShortcut
        onActivated: app.prevSection()
    }
    Shortcut {
        sequence: "Alt+Right"
        context: Qt.WindowShortcut
        onActivated: app.nextSection()
    }
}
