import QtQuick
import Konsolos.Common

// The page of one app: what it is, and installing, opening and removing it.
FocusScope {
    id: root

    property var details: ({})

    signal openRequested()
    signal closeRequested()

    readonly property string packageName: details.package || ""
    readonly property bool installed: details.installed === true
    readonly property bool mine: PackageJob.package === root.packageName
                                 && (PackageJob.action === "install" || PackageJob.action === "remove")
    readonly property bool asking: PackageJob.state === PackageJob.Password && root.mine
    readonly property bool ready: !PackageJob.busy && !root.asking
    // "install" or "remove" while the page asks if it should go on. The question starts on
    // Cancel, so that a key pressed twice does nothing.
    property string confirming: ""

    // The buttons that make sense now; the arrow keys move between them.
    readonly property var buttons: {
        if (!root.ready || root.packageName.length === 0)
            return []
        if (root.confirming.length > 0) {
            const install = root.confirming === "install"
            return [{ "action": "cancel", "label": qsTr("Vazgeç") },
                    { "action": root.confirming, "label": install ? qsTr("Kur") : qsTr("Kaldır"),
                      "primary": install, "danger": !install }]
        }
        if (!root.installed)
            return [{ "action": "install", "label": qsTr("Kur"), "primary": true }]
        const list = []
        if (root.details.canOpen)
            list.push({ "action": "open", "label": qsTr("Aç"), "primary": true })
        if (root.details.removable === true)
            list.push({ "action": "remove", "danger": true, "label": qsTr("Kaldır") })
        return list
    }
    property int current: 0

    readonly property var hints: {
        if (root.asking)
            return [{ "key": "ENTER", "label": qsTr("Sürdür") }, { "key": "ESC", "label": qsTr("Vazgeç") }]
        const keys = []
        const button = root.buttons[Math.min(root.current, root.buttons.length - 1)]
        if (button)
            keys.push({ "key": "A", "label": button.label })
        if (root.buttons.length > 1)
            keys.push({ "key": "◀▶", "label": qsTr("Seç") })
        keys.push({ "key": "▲▼", "label": qsTr("Kaydır") })
        keys.push({ "key": "B", "label": root.confirming.length > 0 ? qsTr("Vazgeç") : qsTr("Geri"), "trailing": true })
        return keys
    }

    readonly property string stateLine: {
        if (root.confirming === "install") {
            return root.details.downloadSize > 0
                ? qsTr("%1 kurulsun mu? %2 indirilir.").arg(root.packageName).arg(root.sizeText(root.details.downloadSize))
                : qsTr("%1 kurulsun mu?").arg(root.packageName)
        }
        if (root.confirming === "remove")
            return qsTr("%1 kaldırılsın mı?").arg(root.packageName)
        if (root.mine) {
            switch (PackageJob.state) {
            case PackageJob.Password: return qsTr("Yönetici parolası gerekiyor")
            case PackageJob.Starting:
            case PackageJob.Running:
                return PackageJob.action === "install" ? qsTr("Kuruluyor…") : qsTr("Kaldırılıyor…")
            case PackageJob.Done:
                return PackageJob.action === "install" ? qsTr("Kuruldu") : qsTr("Kaldırıldı")
            case PackageJob.Failed: return PackageJob.error
            }
        }
        if (PackageJob.busy)
            return qsTr("Başka bir paket işi sürüyor…")
        if (root.details.protected)
            return qsTr("Konsolos bu paketi kullanıyor, kaldırılamaz.")
        const needed = root.details.neededBy || []
        if (needed.length > 0)
            return qsTr("Şunlar kullandığı için kaldırılamaz: %1").arg(needed.slice(0, 4).join(", "))
        return ""
    }

    function sizeText(bytes) {
        if (!(bytes > 0))
            return ""
        const mb = bytes / 1000000
        return mb >= 1000 ? qsTr("%1 GB").arg((mb / 1000).toFixed(1))
             : mb >= 10 ? qsTr("%1 MB").arg(mb.toFixed(0)) : qsTr("%1 MB").arg(Math.max(mb, 0.1).toFixed(1))
    }

    readonly property string factsLine: {
        const facts = [root.packageName]
        if (root.details.version)
            facts.push(root.details.version)
        if (!root.installed && root.details.downloadSize > 0)
            facts.push(qsTr("%1 indirilir").arg(root.sizeText(root.details.downloadSize)))
        else if (root.details.installedSize > 0)
            facts.push(qsTr("diskte %1").arg(root.sizeText(root.details.installedSize)))
        return facts.join(" · ")
    }

    function focusPage() {
        if (root.asking)
            job.focusPassword()
        else
            root.forceActiveFocus()
    }

    function trigger(index) {
        const button = root.buttons[index]
        if (!button)
            return
        if (button.action === "open") {
            root.openRequested()
        } else if (button.action === "cancel") {
            root.stopAsking()
        } else if (root.confirming !== button.action) {
            root.current = 0
            root.confirming = button.action
        } else {
            root.stopAsking()
            PackageJob.run(button.action, root.packageName)
        }
    }

    function stopAsking() {
        root.confirming = ""
        root.current = 0
    }

    function back() {
        if (root.asking) {
            job.back()
        } else if (root.confirming.length > 0) {
            root.stopAsking()
        } else {
            PackageJob.dismiss()
            root.closeRequested()
        }
        return true
    }

    onPackageNameChanged: {
        root.stopAsking()
        flick.contentY = 0
    }
    onInstalledChanged: root.stopAsking()
    onVisibleChanged: root.stopAsking()
    onAskingChanged: if (root.visible) root.focusPage()

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            event.accepted = root.back()
        } else if (root.asking) {
            return
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (!event.isAutoRepeat)
                root.trigger(Math.min(root.current, root.buttons.length - 1))
            event.accepted = true
        } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
            const last = Math.max(0, root.buttons.length - 1)
            root.current = Math.max(0, Math.min(last, root.current + (event.key === Qt.Key_Right ? 1 : -1)))
            event.accepted = true
        } else if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
            const step = event.key === Qt.Key_Down ? 60 : -60
            const end = Math.max(0, flick.contentHeight - flick.height)
            flick.contentY = Math.max(0, Math.min(end, flick.contentY + step))
            event.accepted = true
        }
    }

    Item {
        id: head
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
        height: 64

        Item {
            id: picture
            width: 64; height: 64

            Rectangle {
                anchors.fill: parent
                visible: image.status !== Image.Ready
                radius: 12
                color: Theme.appTint("store")
                KIcon { anchors.centerIn: parent; name: "store"; color: Theme.appColor("store"); size: 34 }
            }
            Image {
                id: image
                anchors.fill: parent
                source: root.details.iconPath ? "file://" + root.details.iconPath : ""
                sourceSize: Qt.size(128, 128)
                fillMode: Image.PreserveAspectFit
            }
        }

        Column {
            anchors { left: picture.right; leftMargin: 14; right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 4

            Text {
                width: parent.width
                text: root.details.name || ""
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Theme.text
                font { family: Theme.mono; pixelSize: 18; bold: true }
            }
            Text {
                width: parent.width
                text: root.details.summary || ""
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 12 }
            }
            Text {
                width: parent.width
                text: root.factsLine
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }
    }

    Column {
        id: actions
        anchors { left: parent.left; right: parent.right; top: head.bottom; margins: 14; topMargin: 12 }
        spacing: 8

        Row {
            spacing: 8
            visible: root.buttons.length > 0

            Repeater {
                model: root.buttons
                delegate: Rectangle {
                    id: button
                    required property var modelData
                    required property int index
                    readonly property bool primary: button.modelData.primary === true
                    readonly property bool danger: button.modelData.danger === true
                    readonly property bool focused: root.current === button.index

                    width: Math.max(110, label.implicitWidth + 28)
                    height: 36
                    radius: 8
                    color: button.primary ? Theme.appColor("store") : button.danger ? Theme.dangerTint : Theme.keycap
                    border.width: button.focused ? 2 : (button.danger ? 1 : 0)
                    border.color: button.focused ? Theme.text : Theme.dangerBorder

                    Text {
                        id: label
                        anchors.centerIn: parent
                        text: button.modelData.label
                        color: button.primary ? Theme.ink : button.danger ? Theme.danger : Theme.text
                        font { family: Theme.mono; pixelSize: 13; bold: true }
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: { root.current = button.index; root.trigger(button.index) }
                    }
                }
            }
        }

        Text {
            width: parent.width
            visible: text.length > 0
            text: root.stateLine
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            color: root.mine && PackageJob.state === PackageJob.Failed ? Theme.danger
                 : root.mine && PackageJob.state === PackageJob.Done ? Theme.ok : Theme.textSoft
            font { family: Theme.mono; pixelSize: 12 }
        }

        KJobPanel {
            id: job
            width: parent.width
            visible: root.mine
            kind: "store"
        }

        Text {
            width: parent.width
            visible: root.details.graphical === true && !root.mine
            text: qsTr("Masaüstü uygulaması: pencereleri 640×480 ekrana sığmayabilir.")
            wrapMode: Text.WordWrap
            color: Theme.warnText
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    Flickable {
        id: flick
        anchors {
            left: parent.left; right: parent.right; top: actions.bottom; bottom: parent.bottom
            leftMargin: 14; rightMargin: 14; topMargin: 12; bottomMargin: 8
        }
        clip: true
        contentHeight: description.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        Text {
            id: description
            width: flick.width
            text: root.details.description || ""
            // The catalogue uses <p>, <ul>, <li>, <em> and <code>; package texts are plain.
            textFormat: root.details.rich ? Text.RichText : Text.PlainText
            wrapMode: Text.Wrap
            color: Theme.textSoft
            lineHeight: 1.15
            font { family: Theme.sans; pixelSize: 13 }
        }
    }
}
