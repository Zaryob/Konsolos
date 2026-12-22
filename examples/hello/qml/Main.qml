import QtQuick
import Konsolos.UI

// Example app: a counter that is kept in the app's own folder, and a
// notification button. Tabs switch with L/R, B closes the app.
KApplication {
    id: app
    title: "Hello"
    tabs: ["Counter", "About"]
    hints: currentTab === 0 ? [
        { "key": "A", "label": "Add one" },
        { "key": "X", "label": "Notify" },
        { "key": "L/R", "label": "Tab" }
    ] : [ { "key": "L/R", "label": "Tab" } ]

    property int count: parseInt(KApp.readText("count.txt") || "0")

    function bump() {
        count++
        KApp.writeText("count.txt", String(count))
    }

    initialPage: KPage {
        focus: true
        Keys.onPressed: (event) => {
            if (app.currentTab !== 0) return
            if (event.key === Qt.Key_A || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                app.bump(); event.accepted = true
            } else if (event.key === Qt.Key_X) {
                KApp.notify("Counter: " + app.count); event.accepted = true
            }
        }

        Row {
            visible: app.currentTab === 0
            anchors.centerIn: parent
            spacing: 16
            KCard { caption: "Counter"; value: String(app.count); detail: "kept in its own folder"; current: true; accent: app.accent }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                KButton { key: "A"; text: "Add one"; primary: true; accent: app.accent; onClicked: app.bump() }
                KButton { key: "X"; text: "Notify"; onClicked: KApp.notify("Counter: " + app.count) }
            }
        }

        Text {
            visible: app.currentTab === 1
            anchors.centerIn: parent
            width: parent.width - 80
            wrapMode: Text.Wrap
            color: "#C9D1D9"
            font.family: "JetBrains Mono"
            text: "This is the example app of the Konsolos app framework: " + KApp.id
                  + ". It has no network permission and writes files only to its own folder."
        }
    }
}
