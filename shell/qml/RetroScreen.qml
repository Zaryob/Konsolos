import QtQuick
import PT35

// Konsol modu yer tutucusu. Kendi libretro ön yüzü yazılınca bu ekran
// tasarımdaki sistem seçimi / oyun listesi / oyun içi menüye dönüşecek.
// Şimdilik RetroArch kuruluysa onu açmayı önerir.
FocusScope {
    id: root
    signal backRequested()
    signal retroarchRequested()

    Keys.onEscapePressed: backRequested()
    Keys.onPressed: (event) => {
        // Oyun tuşları klavye harfi gönderiyor (doğrulanmalı): B = geri, A = aç
        if (event.key === Qt.Key_B) { backRequested(); event.accepted = true }
        else if (event.key === Qt.Key_A || event.key === Qt.Key_Return) { retroarchRequested(); event.accepted = true }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.retroBg

        Column {
            anchors.centerIn: parent
            spacing: 14
            width: 420

            Text {
                text: "KONSOL"
                color: Theme.retroAccent
                font { family: Theme.display; pixelSize: 14; bold: true; letterSpacing: 1 }
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "Konsol modu henüz iskelet halinde."
                color: Theme.retroText
                font { family: Theme.display; pixelSize: 26; bold: true }
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "Sıradaki adım: libretro çekirdeklerini doğrudan bu kabuğa yükleyen ön yüz. O zamana kadar A ile RetroArch açılır (kuruluysa)."
                color: "#A7AACB"
                font { family: Theme.sans; pixelSize: 13 }
            }
        }

        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 34
            color: "#0C0E1F"
            Row {
                anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
                spacing: 16
                KeyHint { key: "A"; label: "RetroArch"; capColor: Theme.retroAccent; capTextColor: "#1A0E0A" }
                KeyHint { key: "B"; label: "Terminal"; capColor: "#2E3260" }
            }
        }
    }
}
