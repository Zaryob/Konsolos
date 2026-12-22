import QtQuick
import Konsolos.Common

// Host key confirmation / change warning.
FocusScope {
    id: root

    property string verdict: ""
    property var info: ({})

    signal accepted()
    signal cancelled()

    readonly property bool isChanged: root.verdict === "changed"
    readonly property var keyList: {
        if (root.info && root.info.keys !== undefined && root.info.keys !== null)
            return root.info.keys
        return []
    }
    readonly property string hostText: {
        const host = root.info && root.info.host !== undefined ? String(root.info.host) : ""
        const port = root.info && root.info.port !== undefined ? String(root.info.port) : "22"
        return host.length > 0 ? host + ":" + port : ""
    }

    property int focusIndex: 1

    // focus is not set here: while hidden it would take the page's focus and swallow keys.
    visible: false

    onVisibleChanged: {
        // Give up our own focus when hiding; the page takes the keys back with forceActiveFocus.
        if (!root.visible)
            root.focus = false
    }

    function open(v, i) {
        root.verdict = v
        root.info = (i && typeof i === "object") ? i : ({})
        root.focusIndex = root.isChanged ? 0 : 1
        root.visible = true
        root.forceActiveFocus()
    }

    function close() {
        // Give up the hidden box's focus before the page takes it back.
        root.focus = false
        root.visible = false
    }

    function activate(index) {
        if (root.isChanged || index !== 0)
            root.cancelled()
        else
            root.accepted()
    }

    Keys.onPressed: (event) => {
        if (!root.visible) {
            event.accepted = false
            return
        }
        event.accepted = true
        if (event.key === Qt.Key_Escape) {
            root.cancelled()
            return
        }
        if (root.isChanged) {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                root.cancelled()
            return
        }
        if (event.key === Qt.Key_Left) {
            root.focusIndex = 0
        } else if (event.key === Qt.Key_Right) {
            root.focusIndex = 1
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            root.activate(root.focusIndex)
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim

        MouseArea {
            anchors.fill: parent
        }
    }

    Rectangle {
        id: panel
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 520)
        height: content.implicitHeight + 36
        radius: 12
        color: Theme.sheetBg
        border.width: 2
        border.color: root.isChanged ? Theme.danger : Theme.border

        Column {
            id: content
            anchors {
                left: parent.left
                right: parent.right
                top: parent.top
                margins: 18
            }
            spacing: 10

            Text {
                width: parent.width
                text: root.isChanged ? qsTr("Sunucunun kimliği değişmiş")
                                     : qsTr("Bu sunucuya ilk bağlantı")
                color: root.isChanged ? Theme.danger : Theme.text
                wrapMode: Text.Wrap
                font { family: Theme.display; pixelSize: 17; bold: true }
            }

            Text {
                width: parent.width
                visible: root.hostText.length > 0
                text: root.hostText
                color: Theme.textSoft
                font { family: Theme.mono; pixelSize: 13 }
            }

            Column {
                width: parent.width
                spacing: 4
                visible: !root.isChanged

                Repeater {
                    model: root.keyList
                    delegate: Text {
                        required property var modelData
                        width: parent.width
                        text: (modelData && modelData.type !== undefined
                               ? String(modelData.type) : "")
                              + "  "
                              + (modelData && modelData.fingerprint !== undefined
                                 ? String(modelData.fingerprint) : "")
                        color: Theme.text
                        wrapMode: Text.WrapAnywhere
                        font { family: Theme.mono; pixelSize: 12 }
                    }
                }
            }

            Text {
                width: parent.width
                visible: !root.isChanged
                text: qsTr("Parmak izini sunucunun sahibinden doğrulayın.")
                color: Theme.textSoft
                wrapMode: Text.Wrap
                font { family: Theme.sans; pixelSize: 13 }
            }

            Text {
                width: parent.width
                visible: root.isChanged
                text: qsTr("Eski parmak izi: %1").arg(root.info
                    && root.info.oldFingerprint !== undefined
                    ? String(root.info.oldFingerprint) : "")
                color: Theme.muted
                wrapMode: Text.WrapAnywhere
                font { family: Theme.mono; pixelSize: 12 }
            }

            Text {
                width: parent.width
                visible: root.isChanged
                text: qsTr("Yeni parmak izi: %1").arg(root.info
                    && root.info.newFingerprint !== undefined
                    ? String(root.info.newFingerprint) : "")
                color: Theme.danger
                wrapMode: Text.WrapAnywhere
                font { family: Theme.mono; pixelSize: 12 }
            }

            Text {
                width: parent.width
                visible: root.isChanged
                text: qsTr("Bağlantı açılmadı. Sunucu yeniden kurulmuş olabilir ya da araya giren biri olabilir. Değişikliği doğruladıysanız eski kaydı terminalde silin:")
                color: Theme.textSoft
                wrapMode: Text.Wrap
                font { family: Theme.sans; pixelSize: 13 }
            }

            Text {
                width: parent.width
                visible: root.isChanged
                text: root.info && root.info.removeCommand !== undefined
                      ? String(root.info.removeCommand) : ""
                color: Theme.text
                wrapMode: Text.WrapAnywhere
                font { family: Theme.mono; pixelSize: 12 }
            }

            Row {
                width: parent.width
                spacing: 10

                Rectangle {
                    visible: !root.isChanged
                    width: 168
                    height: 34
                    radius: 8
                    color: root.focusIndex === 0 ? Theme.appColor("ssh") : Theme.panel
                    border.width: 1
                    border.color: root.focusIndex === 0 ? Theme.textSoft : Theme.border

                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Güven ve bağlan")
                        color: root.focusIndex === 0 ? "#06121F" : Theme.text
                        font { family: Theme.mono; pixelSize: 13; bold: root.focusIndex === 0 }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.accepted()
                    }
                }

                Rectangle {
                    visible: !root.isChanged
                    width: 110
                    height: 34
                    radius: 8
                    color: root.focusIndex === 1 ? Theme.panelActive : Theme.panel
                    border.width: 1
                    border.color: root.focusIndex === 1 ? Theme.textSoft : Theme.border

                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Vazgeç")
                        color: Theme.text
                        font { family: Theme.mono; pixelSize: 13; bold: root.focusIndex === 1 }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.cancelled()
                    }
                }

                Rectangle {
                    visible: root.isChanged
                    width: 110
                    height: 34
                    radius: 8
                    color: Theme.panel
                    border.width: 1
                    border.color: Theme.border

                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Kapat")
                        color: Theme.text
                        font { family: Theme.mono; pixelSize: 13 }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.cancelled()
                    }
                }
            }
        }
    }
}
