import QtQuick
import Konsolos.System
import Konsolos.Common

// System updates: the waiting packages, and checking for and installing them.
FocusScope {
    id: root

    property bool shown: false
    property var updater: null

    signal closeRequested()

    readonly property color appColor: Theme.appColor("system")
    readonly property int phase: updater ? updater.state : Updater.Idle
    readonly property bool asking: phase === Updater.Password
    readonly property bool failed: phase === Updater.Failed
    readonly property int count: updater ? updater.packages.length : 0

    readonly property string headline: {
        switch (root.phase) {
        case Updater.Password: return qsTr("Yönetici parolası gerekiyor")
        case Updater.Starting: return qsTr("Başlatılıyor…")
        case Updater.Checking: return qsTr("Güncellemelere bakılıyor…")
        case Updater.Installing: return qsTr("Güncellemeler kuruluyor…")
        case Updater.Installed: return qsTr("Güncellemeler kuruldu")
        case Updater.Failed: return root.updater.error
        }
        return root.count > 0 ? qsTr("%n paket güncellenebilir", "", root.count) : qsTr("Sistem güncel")
    }

    readonly property string detail: {
        switch (root.phase) {
        case Updater.Password: return qsTr("Oturum açarken yazdığınız parola")
        case Updater.Checking: return root.updater.step
        case Updater.Installing: return qsTr("%1 Bu ekrandan çıkabilirsiniz, kurulum sürer.").arg(root.updater.step).trim()
        case Updater.Installed:
            if (root.updater.restartNeeded)
                return qsTr("Bitirmek için cihazı yeniden başlatın.")
            return root.count > 0
                ? qsTr("%n paket kendiliğinden kurulamadı; terminalde: sudo apt full-upgrade", "", root.count) : ""
        case Updater.Failed: return qsTr("Son satırlar:")
        }
        return ""
    }

    // The keys that work now, for the hint bar.
    readonly property var hints: {
        const back = { "key": "B", "label": qsTr("Geri"), "trailing": true }
        if (root.asking)
            return [{ "key": "ENTER", "label": qsTr("Sürdür") }, { "key": "ESC", "label": qsTr("Vazgeç") }]
        if (!root.updater || root.updater.busy)
            return [back]
        const keys = []
        if (root.count > 0)
            keys.push({ "key": "A", "label": qsTr("Tümünü kur") })
        keys.push({ "key": "Y", "label": qsTr("Yeniden bak") })
        keys.push(back)
        return keys
    }

    function focusList() {
        if (root.asking)
            password.input.forceActiveFocus()
        else
            list.forceActiveFocus()
    }

    function back() {
        if (root.asking)
            root.updater.cancelPassword()
        else
            root.closeRequested()
        return true
    }

    function installAll() {
        if (root.updater && !root.updater.busy && root.count > 0)
            root.updater.install()
    }

    onShownChanged: {
        if (!shown || !updater)
            return
        updater.refresh()
        focusList()
    }

    onAskingChanged: {
        password.text = ""
        password.revealed = false
        if (root.shown)
            root.focusList()
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            event.accepted = root.back()
        } else if (root.asking) {
            return
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            root.installAll()
            event.accepted = true
        } else if (event.key === Qt.Key_Y) {
            if (root.updater)
                root.updater.check()
            event.accepted = true
        }
    }

    Column {
        id: top
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 6

        Item {
            width: parent.width
            height: 34

            Text {
                anchors { left: parent.left; right: buttons.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                text: root.headline
                elide: Text.ElideRight
                color: root.failed ? Theme.danger : Theme.text
                font { family: Theme.mono; pixelSize: 15; bold: true }
            }

            Row {
                id: buttons
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                spacing: 8
                visible: !root.asking && root.updater !== null && !root.updater.busy

                Repeater {
                    model: root.count > 0 ? [qsTr("Yeniden bak"), qsTr("Tümünü kur")] : [qsTr("Yeniden bak")]
                    delegate: Rectangle {
                        id: button
                        required property string modelData
                        required property int index
                        readonly property bool primary: button.index === 1
                        width: buttonText.implicitWidth + 24
                        height: 34
                        radius: 7
                        color: button.primary ? root.appColor : Theme.keycap

                        Text {
                            id: buttonText
                            anchors.centerIn: parent
                            text: button.modelData
                            color: button.primary ? Theme.ink : Theme.text
                            font { family: Theme.mono; pixelSize: 12; bold: true }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: button.primary ? root.installAll() : root.updater.check()
                        }
                    }
                }
            }
        }

        Text {
            width: parent.width
            visible: text.length > 0
            text: root.detail
            elide: Text.ElideRight
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }

        Rectangle {
            id: bar
            width: parent.width
            height: 8
            radius: 4
            visible: root.updater !== null && root.updater.busy
            color: Theme.bar
            clip: true

            readonly property real value: root.updater ? root.updater.progress : -1

            Rectangle {
                id: fill
                height: parent.height
                radius: 4
                color: root.appColor
                width: bar.value >= 0 ? parent.width * bar.value : parent.width / 4

                // No percentage yet: a piece that moves back and forth.
                SequentialAnimation on x {
                    running: bar.visible && bar.value < 0
                    loops: Animation.Infinite
                    onStopped: fill.x = 0
                    NumberAnimation { from: 0; to: bar.width * 3 / 4; duration: 900; easing.type: Easing.InOutQuad }
                    NumberAnimation { from: bar.width * 3 / 4; to: 0; duration: 900; easing.type: Easing.InOutQuad }
                }
            }
        }

        KField {
            id: password
            width: parent.width
            visible: root.asking
            kind: "system"
            label: qsTr("Parola")
            password: true
            error: root.asking ? root.updater.error : ""
            onAccepted: root.updater.submitPassword(text)
        }

        Rectangle {
            width: parent.width
            height: logText.implicitHeight + 16
            visible: root.failed && logText.text.length > 0
            radius: 9
            color: Theme.panel
            border.width: 1
            border.color: Theme.border

            Text {
                id: logText
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8 }
                text: root.updater ? root.updater.log : ""
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 14
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 10 }
            }
        }
    }

    ListView {
        id: list
        anchors {
            left: parent.left; right: parent.right; top: top.bottom; bottom: parent.bottom
            leftMargin: 12; rightMargin: 12; topMargin: 8; bottomMargin: 8
        }
        clip: true
        spacing: 2
        visible: !root.failed
        opacity: root.asking ? 0.4 : 1
        model: root.updater ? root.updater.packages : []
        boundsBehavior: Flickable.StopAtBounds

        delegate: Rectangle {
            id: row
            required property var modelData
            required property int index
            readonly property bool current: ListView.isCurrentItem && list.activeFocus

            width: ListView.view.width
            height: 36
            radius: 7
            color: row.current ? Theme.appTint("system") : "transparent"

            Text {
                id: name
                anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                width: parent.width * 0.4
                text: row.modelData.name
                elide: Text.ElideRight
                color: Theme.text
                font { family: Theme.mono; pixelSize: 13 }
            }
            Text {
                anchors { left: name.right; leftMargin: 10; right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                horizontalAlignment: Text.AlignRight
                text: qsTr("%1 → %2").arg(row.modelData.oldVersion).arg(row.modelData.newVersion)
                elide: Text.ElideMiddle
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: { list.currentIndex = row.index; list.forceActiveFocus() }
            }
        }
    }
}
