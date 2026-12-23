import QtQuick
import Konsolos.Common
import Konsolos.Apps

// Installing a package: pick a .kpk, then the permission screen; A installs.
FocusScope {
    id: root

    required property AppRegistry registry
    signal closed()

    readonly property var p: registry.pending
    readonly property bool reviewing: p && p.id !== undefined

    function open() {
        registry.refreshPackages()
        visible = true
        list.currentIndex = 0
        forceActiveFocus()
    }
    function close() {
        registry.cancel()
        visible = false
        closed()
    }

    visible: false
    Keys.onPressed: (event) => {
        const a = event.key === Qt.Key_A || event.key === Qt.Key_Return || event.key === Qt.Key_Enter
        if (event.key === Qt.Key_B || event.key === Qt.Key_Escape) {
            if (root.reviewing) registry.cancel(); else root.close()
        } else if (!root.reviewing && event.key === Qt.Key_Up) {
            list.decrementCurrentIndex()
        } else if (!root.reviewing && event.key === Qt.Key_Down) {
            list.incrementCurrentIndex()
        } else if (a && !root.reviewing && list.currentIndex >= 0 && list.currentIndex < list.count) {
            registry.inspect(registry.packages[list.currentIndex].path)
        } else if (a && root.reviewing) {
            if (registry.confirm()) root.close()
        }
        event.accepted = true
    }

    component SheetButton: Rectangle {
        id: button
        property string key
        property string label
        property bool primary: false
        signal tapped()
        width: buttonRow.implicitWidth + 28
        height: 36
        radius: 8
        color: button.primary ? Theme.accent : Theme.keycap
        Row {
            id: buttonRow
            anchors.centerIn: parent
            spacing: 8
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 18; height: 18; radius: 9
                color: button.primary ? Theme.bg : Theme.panel
                Text { anchors.centerIn: parent; text: button.key; color: button.primary ? Theme.accent : Theme.text
                       font { family: Theme.mono; pixelSize: 11; weight: Font.Bold } }
            }
            Text { anchors.verticalCenter: parent.verticalCenter; text: button.label
                   color: button.primary ? Theme.bg : Theme.text
                   font { family: Theme.mono; pixelSize: 13; weight: Font.Bold } }
        }
        TapHandler { onTapped: button.tapped() }
    }

    Rectangle { anchors.fill: parent; color: Theme.scrim }

    Rectangle {
        anchors.centerIn: parent
        width: parent.width - 40
        height: root.reviewing ? review.implicitHeight + 32 : parent.height - 40
        radius: 12
        color: Theme.sheetBg
        border.color: Theme.border

        // Step 1: packages
        Column {
            visible: !root.reviewing
            anchors { fill: parent; margins: 16 }
            spacing: 8
            Text { text: qsTr("Paket kur"); color: Theme.text; font { family: Theme.mono; pixelSize: 16; weight: Font.Bold } }
            Text { text: qsTr("~/Downloads, ~/indirilen ve ev klasöründeki .kpk dosyaları"); color: Theme.muted
                   font { family: Theme.mono; pixelSize: 11 } }
            ListView {
                id: list
                width: parent.width
                height: parent.height - 90
                clip: true
                model: root.registry.packages
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    height: 34
                    radius: 6
                    color: ListView.isCurrentItem ? Theme.panelActive : "transparent"
                    border.color: ListView.isCurrentItem ? Theme.accent : "transparent"
                    Text { anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                           text: parent.modelData.name; color: Theme.text; font { family: Theme.mono; pixelSize: 12 } }
                    Text { anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                           text: Math.round(parent.modelData.size / 1024) + " KB"; color: Theme.muted
                           font { family: Theme.mono; pixelSize: 11 } }
                }
            }
            Text {
                visible: list.count === 0 || root.registry.lastError.length > 0
                width: parent.width
                wrapMode: Text.Wrap
                text: root.registry.lastError.length > 0 ? root.registry.lastError : qsTr("Paket bulunamadı.")
                color: root.registry.lastError.length > 0 ? Theme.danger : Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        // Step 2: permissions
        Column {
            id: review
            visible: root.reviewing
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
            spacing: 6
            Row {
                spacing: 12
                Image { width: 40; height: 40; sourceSize: Qt.size(80, 80)
                        source: root.p.iconPath ? "file://" + root.p.iconPath : "" }
                Column {
                    Text { text: root.p.update ? qsTr("%1 %2 güncellensin mi?").arg(root.p.name).arg(root.p.version)
                                               : qsTr("%1 %2 kurulsun mu?").arg(root.p.name).arg(root.p.version)
                           color: Theme.text; font { family: Theme.mono; pixelSize: 15; weight: Font.Bold } }
                    Text { text: root.p.package + " · " + Math.round((root.p.size || 0) / 1024) + " KB · "
                                 + (root.p.signed ? qsTr("imzalı · %1").arg(root.p.signer) : qsTr("imzasız · geliştirici"))
                           color: root.p.signed ? Theme.ok : Theme.muted; font { family: Theme.mono; pixelSize: 11 } }
                }
            }
            Text { text: qsTr("Bu uygulama şunları istiyor:"); color: Theme.textSoft; font { family: Theme.mono; pixelSize: 12 } }
            Repeater {
                model: [
                    { icon: "wifi", k: qsTr("Ağ"), v: (root.p.network || []).length > 0 ? root.p.network.join(", ") : "—", on: (root.p.network || []).length > 0 },
                    { icon: "bell", k: qsTr("Bildirim"), v: root.p.notifications ? qsTr("kısa bildirim gösterebilir") : "—", on: !!root.p.notifications },
                    { icon: "folder", k: qsTr("Dosyalar"), v: root.p.files === "documents" ? qsTr("Belgeler klasörü") : qsTr("yalnız kendi klasörü"), on: root.p.files === "documents" },
                    { icon: "chip", k: qsTr("GPIO"), v: root.p.gpio ? qsTr("henüz desteklenmiyor") : "—", on: !!root.p.gpio },
                    { icon: "activity", k: qsTr("Arka plan"), v: qsTr("kapanınca durur"), on: false }
                ]
                delegate: Item {
                    required property var modelData
                    width: parent.width
                    height: 26
                    KIcon { anchors.verticalCenter: parent.verticalCenter; name: parent.modelData.icon; size: 14
                            color: parent.modelData.on ? Theme.accent : Theme.muted }
                    Text { anchors { left: parent.left; leftMargin: 24; verticalCenter: parent.verticalCenter }
                           text: parent.modelData.k; width: 100
                           color: Theme.text; font { family: Theme.mono; pixelSize: 12; weight: Font.Bold } }
                    Text { anchors { left: parent.left; leftMargin: 128; right: chip.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                           text: parent.modelData.v; elide: Text.ElideRight; color: Theme.textSoft; font { family: Theme.mono; pixelSize: 11 } }
                    Rectangle {
                        id: chip
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                        height: 18; width: chipText.implicitWidth + 12; radius: 4
                        color: parent.modelData.on ? Theme.accentTint : Theme.keycap
                        Text { id: chipText; anchors.centerIn: parent; text: parent.parent.modelData.on ? qsTr("istiyor") : qsTr("istemiyor")
                               color: parent.parent.modelData.on ? Theme.accent : Theme.muted; font { family: Theme.mono; pixelSize: 10 } }
                    }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.divider }
                }
            }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("SELECT, Ctrl+Shift+Space, Ctrl+Shift+0–8 ve Ctrl+Shift+K kabuğa ayrılmıştır; uygulama bu tuşları alamaz.")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 10 }
            }
            Item { width: 1; height: 4 }
            Item {
                width: parent.width
                height: 36
                SheetButton {
                    key: "A"
                    label: root.p.update ? qsTr("Güncelle") : qsTr("Kur")
                    primary: true
                    onTapped: if (root.registry.confirm()) root.close()
                }
                SheetButton {
                    anchors.right: parent.right
                    key: "B"
                    label: qsTr("Vazgeç")
                    onTapped: root.registry.cancel()
                }
            }
        }
    }
}
