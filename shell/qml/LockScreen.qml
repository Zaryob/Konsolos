import QtQuick
import Konsolos.Common
import Konsolos.Shell

// Kilit ekranı: uygulamaların, pencere seçicinin, hızlı ayarların ve
// bildirimlerin üstünde opak bir katman. Kilitliyken klavye odağı buradadır.
FocusScope {
    id: root
    property SystemInfo info
    property string userName: ""
    property bool locked: false
    property bool screenOff: false
    signal unlocked()

    visible: locked
    focus: locked

    readonly property string hostName: info ? info.hostName : ""
    //: Qt tarih biçimi (QDate::toString); alan sırası dile göre değişebilir
    readonly property string dateFormat: qsTr("d MMMM dddd")
    property bool showPassword: false

    function updateClock() {
        bigClock.text = Qt.formatTime(new Date(), "HH:mm")
        dateText.text = new Date().toLocaleDateString(Qt.locale(), root.dateFormat)
                        + (root.hostName !== "" ? " · " + root.hostName : "")
    }

    function clearPassword() {
        password.text = ""
        errorText.text = ""
        root.showPassword = false
        password.forceActiveFocus()
    }

    function submit() {
        if (auth.busy || password.text.length === 0)
            return
        errorText.text = ""
        root.showPassword = false
        auth.authenticate(password.text)
        password.text = ""
    }

    // Kilitliyken odak burada kalır: arkada odak isteyen bir uygulama olursa geri alınır.
    onActiveFocusChanged: {
        if (root.locked && !root.screenOff && !root.activeFocus)
            Qt.callLater(root.reclaimFocus)
    }

    function reclaimFocus() {
        if (root.locked && !root.screenOff && !root.activeFocus)
            password.forceActiveFocus()
    }

    onLockedChanged: {
        if (locked) {
            updateClock()
            clearPassword()
        } else {
            password.text = ""
            errorText.text = ""
        }
    }

    Component.onCompleted: updateClock()

    PamAuth {
        id: auth
        onSucceeded: root.unlocked()
        onFailed: (message) => {
            errorText.text = message
            password.text = ""
            password.forceActiveFocus()
        }
    }

    Keys.onPressed: (event) => {
        if (!root.locked)
            return
        if (event.key === Qt.Key_F2) {
            root.showPassword = !root.showPassword
            password.forceActiveFocus()
            event.accepted = true
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.bg
        MouseArea { anchors.fill: parent; onClicked: password.forceActiveFocus() }
    }

    Column {
        id: clockBlock
        anchors { top: parent.top; topMargin: 54; horizontalCenter: parent.horizontalCenter }
        spacing: 4

        Text {
            id: bigClock
            anchors.horizontalCenter: parent.horizontalCenter
            color: Theme.text
            font { family: Theme.mono; pixelSize: 56; bold: true; letterSpacing: -1 }
        }
        Text {
            id: dateText
            anchors.horizontalCenter: parent.horizontalCenter
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 13 }
        }
    }

    Timer {
        interval: 5000
        running: true
        repeat: true
        onTriggered: root.updateClock()
    }

    Text {
        id: userLine
        anchors { top: clockBlock.bottom; topMargin: 18; horizontalCenter: parent.horizontalCenter }
        //: %1 = oturum açmış kullanıcı adı
        text: root.userName !== "" ? qsTr("%1 olarak kilitli").arg(root.userName) : qsTr("Kilitli")
        color: Theme.accentSoft
        font { family: Theme.mono; pixelSize: 13 }
    }

    // Parola satırı: giriş ekranındaki terminal istemiyle aynı görünüm.
    Rectangle {
        id: field
        anchors { top: userLine.bottom; topMargin: 18; horizontalCenter: parent.horizontalCenter }
        width: 360
        height: 44
        radius: 10
        color: Theme.panel
        border.width: 2
        border.color: password.activeFocus ? Theme.accent : Theme.border

        Text {
            id: promptText
            anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
            text: (root.userName !== "" ? root.userName : "user") + "@" + root.hostName + " $"
            color: Theme.accent
            font { family: Theme.mono; pixelSize: 13; bold: true }
        }

        TextInput {
            id: password
            anchors {
                left: promptText.right; leftMargin: 10
                right: eyeButton.left; rightMargin: 8
                verticalCenter: parent.verticalCenter
            }
            echoMode: root.showPassword ? TextInput.Normal : TextInput.Password
            passwordCharacter: "•"
            color: Theme.text
            selectionColor: Theme.accent
            font { family: Theme.mono; pixelSize: 15 }
            focus: root.locked
            clip: true
            enabled: !auth.busy
            cursorDelegate: Rectangle {
                width: 9; color: Theme.accent
                visible: password.activeFocus
                SequentialAnimation on opacity {
                    loops: Animation.Infinite; running: password.activeFocus
                    NumberAnimation { to: 0; duration: 1; }
                    PauseAnimation { duration: 500 }
                    NumberAnimation { to: 1; duration: 1; }
                    PauseAnimation { duration: 500 }
                }
            }
            Keys.onReturnPressed: root.submit()
            Keys.onEnterPressed: root.submit()
            Keys.onEscapePressed: root.clearPassword()
        }

        Text {
            anchors {
                left: promptText.right; leftMargin: 10
                right: eyeButton.left; rightMargin: 8
                verticalCenter: parent.verticalCenter
            }
            visible: password.text.length === 0 && !password.inputMethodComposing
            elide: Text.ElideRight
            text: auth.busy ? qsTr("doğrulanıyor…") : qsTr("parola")
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 13 }
        }

        // Parolayı göster/gizle (göz simgesi)
        Item {
            id: eyeButton
            width: 34
            height: parent.height
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            opacity: password.enabled ? 1.0 : 0.35

            readonly property color tint: root.showPassword ? Theme.accent : Theme.muted

            Rectangle {
                anchors.centerIn: parent
                width: 22; height: 13; radius: 6.5
                color: "transparent"
                border.width: 1.5
                border.color: eyeButton.tint
            }
            Rectangle {
                anchors.centerIn: parent
                width: 6; height: 6; radius: 3
                color: eyeButton.tint
                visible: root.showPassword
            }
            Rectangle {
                anchors.centerIn: parent
                width: 26; height: 1.5; radius: 0.75
                color: eyeButton.tint
                rotation: -45
                visible: !root.showPassword
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    root.showPassword = !root.showPassword
                    password.forceActiveFocus()
                }
            }
        }

        MouseArea { anchors.fill: parent; z: -1; onClicked: password.forceActiveFocus() }
    }

    Text {
        id: errorText
        anchors { top: field.bottom; topMargin: 10; horizontalCenter: parent.horizontalCenter }
        width: parent.width - 48
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        color: Theme.danger
        font { family: Theme.mono; pixelSize: 12 }
    }

    HintBar {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        KeyHint { key: "↵"; label: qsTr("Aç"); round: true }
        KeyHint { key: "Esc"; label: qsTr("Temizle") }
        //: Parolayı göster/gizle
        KeyHint { key: "F2"; label: root.showPassword ? qsTr("Gizle") : qsTr("Göster") }
    }
}
