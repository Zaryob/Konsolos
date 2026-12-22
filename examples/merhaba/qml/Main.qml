import QtQuick
import Konsolos.UI

// Example app: a counter that is kept in the app's own folder, and a
// notification button. Tabs switch with L/R, B closes the app.
KApplication {
    id: app
    title: "Merhaba"
    tabs: ["Sayaç", "Hakkında"]
    hints: currentTab === 0 ? [
        { "key": "A", "label": "Artır" },
        { "key": "X", "label": "Bildir" },
        { "key": "L/R", "label": "Sekme" }
    ] : [ { "key": "L/R", "label": "Sekme" } ]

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
                KApp.notify("Sayaç " + app.count); event.accepted = true
            }
        }

        Row {
            visible: app.currentTab === 0
            anchors.centerIn: parent
            spacing: 16
            KCard { caption: "Sayaç"; value: String(app.count); detail: "kendi klasöründe saklanır"; current: true; accent: app.accent }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                KButton { key: "A"; text: "Artır"; primary: true; accent: app.accent; onClicked: app.bump() }
                KButton { key: "X"; text: "Bildir"; onClicked: KApp.notify("Sayaç " + app.count) }
            }
        }

        Text {
            visible: app.currentTab === 1
            anchors.centerIn: parent
            width: parent.width - 80
            wrapMode: Text.Wrap
            color: "#C9D1D9"
            font.family: "JetBrains Mono"
            text: "Bu uygulama Konsolos uygulama çatısının örneğidir: " + KApp.id
                  + ". Ağ izni yok; dosyaları yalnız kendi klasörüne yazar."
        }
    }
}
