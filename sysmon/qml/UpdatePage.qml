import QtQuick
import Konsolos.System
import Konsolos.Common

// System updates: the waiting packages, and checking for and installing them.
FocusScope {
    id: root

    property bool shown: false
    property var updates: null
    property string kind: "system"

    signal closeRequested()

    readonly property color appColor: Theme.appColor(root.kind)
    readonly property bool asking: PackageJob.state === PackageJob.Password
    readonly property bool failed: PackageJob.state === PackageJob.Failed
    readonly property bool upgrading: PackageJob.action === "upgrade"
                                      || (PackageJob.action === "install" && PackageJob.package === "konsolos")
    readonly property int count: updates ? updates.packages.length : 0
    // A new version of Konsolos itself; it can be installed on its own.
    readonly property var own: updates ? updates.packages.find((p) => p.name === "konsolos") || null : null

    // While the page asks if everything should be installed. The question starts on Cancel,
    // so that a key pressed twice does nothing.
    property bool confirming: false
    property int choice: 0          // 0 cancel, 1 install
    property bool ownOnly: false

    readonly property string headline: {
        if (root.confirming)
            return root.ownOnly && root.own ? qsTr("Konsolos %1 kurulsun mu?").arg(root.own.newVersion)
                                            : qsTr("%n paket kurulsun mu?", "", root.count)
        switch (PackageJob.state) {
        case PackageJob.Password: return qsTr("Yönetici parolası gerekiyor")
        case PackageJob.Starting: return qsTr("Başlatılıyor…")
        case PackageJob.Running:
            if (PackageJob.action === "check") return qsTr("Güncellemelere bakılıyor…")
            if (root.upgrading) return qsTr("Güncellemeler kuruluyor…")
            return qsTr("Başka bir paket işi sürüyor…")
        case PackageJob.Done:
            if (root.upgrading) return qsTr("Güncellemeler kuruldu")
            break
        case PackageJob.Failed: return PackageJob.error
        }
        return root.count > 0 ? qsTr("%n paket güncellenebilir", "", root.count) : qsTr("Sistem güncel")
    }

    readonly property string detail: {
        if (PackageJob.state !== PackageJob.Done || !root.upgrading)
            return ""
        if (PackageJob.restartNeeded)
            return qsTr("Bitirmek için cihazı yeniden başlatın.")
        return root.count > 0
            ? qsTr("%n paket kendiliğinden kurulamadı; terminalde: sudo apt full-upgrade", "", root.count) : ""
    }

    // The keys that work now, for the hint bar.
    readonly property var hints: {
        const back = { "key": "B", "label": root.kind === "store" ? qsTr("Çık") : qsTr("Geri"), "trailing": true }
        if (root.asking)
            return [{ "key": "ENTER", "label": qsTr("Sürdür") }, { "key": "ESC", "label": qsTr("Vazgeç") }]
        if (PackageJob.busy)
            return [back]
        if (root.confirming)
            return [{ "key": "A", "label": root.choice === 1 ? qsTr("Kur") : qsTr("Vazgeç") },
                    { "key": "◀▶", "label": qsTr("Seç") },
                    { "key": "B", "label": qsTr("Vazgeç"), "trailing": true }]
        const keys = []
        if (root.count > 0)
            keys.push({ "key": "A", "label": qsTr("Tümünü kur") })
        if (root.own && root.count > 1)
            keys.push({ "key": "X", "label": qsTr("Yalnız Konsolos") })
        keys.push({ "key": "Y", "label": qsTr("Yeniden bak") })
        keys.push(back)
        return keys
    }

    function focusList() {
        if (root.asking)
            job.focusPassword()
        else
            list.forceActiveFocus()
    }

    function back() {
        if (root.confirming) {
            root.confirming = false
            return true
        }
        if (job.back())
            return true
        // In the store this is a section, not a page opened on top.
        if (root.kind === "store")
            return false
        root.closeRequested()
        return true
    }

    function installAll() {
        if (root.count === 0 || PackageJob.busy)
            return
        root.ownOnly = false
        root.choice = 0
        root.confirming = true
    }

    function installOwn() {
        if (!root.own || PackageJob.busy)
            return
        root.ownOnly = true
        root.choice = 0
        root.confirming = true
    }

    function answer(choice) {
        root.confirming = false
        if (choice === 1)
            root.ownOnly ? PackageJob.run("install", "konsolos") : PackageJob.run("upgrade")
    }

    function check() {
        PackageJob.run("check")
    }

    onShownChanged: {
        root.confirming = false
        if (!shown || !updates)
            return
        PackageJob.dismiss()
        updates.refresh()
        focusList()
    }

    onAskingChanged: if (root.shown) root.focusList()
    onCountChanged: root.confirming = false

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            event.accepted = root.back()
        } else if (root.asking) {
            return
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (!event.isAutoRepeat)
                root.confirming ? root.answer(root.choice) : root.installAll()
            event.accepted = true
        } else if (root.confirming) {
            if (event.key === Qt.Key_Left || event.key === Qt.Key_Right)
                root.choice = event.key === Qt.Key_Right ? 1 : 0
            event.accepted = true
        } else if (event.key === Qt.Key_X && root.own) {
            root.installOwn()
            event.accepted = true
        } else if (event.key === Qt.Key_Y) {
            root.check()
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
                visible: !root.asking && !PackageJob.busy

                Repeater {
                    model: root.confirming ? [qsTr("Vazgeç"), qsTr("Kur")]
                         : root.count > 0 ? [qsTr("Yeniden bak"), qsTr("Tümünü kur")] : [qsTr("Yeniden bak")]
                    delegate: Rectangle {
                        id: button
                        required property string modelData
                        required property int index
                        readonly property bool primary: button.index === 1
                        width: buttonText.implicitWidth + 24
                        height: 34
                        radius: 7
                        color: button.primary ? root.appColor : Theme.keycap
                        border.width: root.confirming && root.choice === button.index ? 2 : 0
                        border.color: Theme.text

                        Text {
                            id: buttonText
                            anchors.centerIn: parent
                            text: button.modelData
                            color: button.primary ? Theme.ink : Theme.text
                            font { family: Theme.mono; pixelSize: 12; bold: true }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.confirming ? root.answer(button.index)
                                     : button.primary ? root.installAll() : root.check()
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

        KJobPanel {
            id: job
            width: parent.width
            kind: root.kind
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
        // Konsolos first.
        model: !root.updates ? [] : !root.own ? root.updates.packages
             : [root.own].concat(root.updates.packages.filter((p) => p !== root.own && p.name !== "konsolos"))
        boundsBehavior: Flickable.StopAtBounds

        delegate: Rectangle {
            id: row
            required property var modelData
            required property int index
            readonly property bool own: modelData.name === "konsolos"
            readonly property bool current: ListView.isCurrentItem && list.activeFocus

            width: ListView.view.width
            height: 36
            radius: 7
            color: row.current ? Theme.appTint(root.kind) : "transparent"

            Text {
                id: name
                anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                width: parent.width * 0.4
                text: row.own ? "Konsolos" : row.modelData.name
                elide: Text.ElideRight
                color: row.own ? root.appColor : Theme.text
                font { family: Theme.mono; pixelSize: 13; bold: row.own }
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
