import QtQuick
import QtQuick.Window
import Konsolos.Common
import Konsolos.Greeter

// The Konsolos login screen (a greetd greeter), 640x480.
// Keyboard: ◀▶ choose the user, ↵ logs in, F2 shows or hides the password,
// F3 changes the keyboard layout, F10 shuts down, F11 restarts.
// Touch: user card, password box, eye button and layout chip.
Window {
    id: win
    width: Theme.screenWidth
    height: Theme.screenHeight
    visible: true
    visibility: Qt.platform.os === "linux" && Qt.application.arguments.indexOf("--window") < 0
                ? Window.FullScreen : Window.Windowed
    color: Theme.bg
    title: qsTr("konsolos giriş")
    Component.onCompleted: { requestActivate(); password.forceActiveFocus() }

    SystemInfo { id: sys }
    GreeterBackend { id: backend }
    GreetdClient {
        id: greetd
        onLoginFailed: (reason) => {
            root.message = reason
            root.messageIsError = true
            root.question = ""
            root.showPassword = false
            password.text = ""
            password.forceActiveFocus()
        }
        onInfo: (text) => { root.message = text; root.messageIsError = false }
        onQuestionAsked: (text) => {
            root.question = text
            root.showPassword = false
            password.text = ""
            password.forceActiveFocus()
        }
        onSessionStarted: Qt.quit()
    }

    Item {
        id: root
        anchors.fill: parent
        focus: true

        property string message: greetd.available ? "" : qsTr("greetd bulunamadı: önizleme kipi")
        property bool messageIsError: false
        property string question: ""
        property string pendingPower: ""
        property bool showPassword: false
        property var currentUser: users.count > 0 ? backend.users[users.currentIndex] : null

        //: Qt date format pattern (QDate::toString syntax); the field order may change with the language
        readonly property string dateFormat: qsTr("d MMMM dddd")

        // If PAM asks for something other than a password, the answer is not hidden.
        readonly property bool visibleQuestion: question !== ""
                    && question.toLowerCase().indexOf("parola") < 0
                    && question.toLowerCase().indexOf("password") < 0

        function setPasswordShown(shown) {
            showPassword = shown
            password.forceActiveFocus()
        }

        function submit() {
            if (!currentUser || greetd.busy && question === "")
                return
            if (question !== "") {
                greetd.respond(password.text)
                password.text = ""
                question = ""
                showPassword = false
                return
            }
            backend.lastUser = currentUser.name
            message = ""
            greetd.login(currentUser.name, password.text)
            password.text = ""
            showPassword = false
        }

        function changeLayout() {
            if (greetd.busy || backend.layouts.length < 2 || layoutTimer.running)
                return
            message = qsTr("Klavye düzeni değişiyor…")
            messageIsError = false
            layoutTimer.restart()
        }

        function power(kind) {
            // The same key has to be pressed twice, to avoid shutting down by accident.
            if (pendingPower === kind) {
                kind === "off" ? backend.powerOff() : backend.reboot()
                return
            }
            pendingPower = kind
            message = kind === "off" ? qsTr("Kapatmak için F10'a tekrar bas")
                                     : qsTr("Yeniden başlatmak için F11'e tekrar bas")
            messageIsError = false
            powerReset.restart()
        }
        Timer { id: powerReset; interval: 3000; onTriggered: { root.pendingPower = ""; root.message = "" } }

        // Changing the layout ends the process with code 10; the wrapper script starts it again.
        Timer { id: layoutTimer; interval: 150; onTriggered: backend.switchLayout() }

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_F2) { root.setPasswordShown(!root.showPassword); event.accepted = true }
            else if (event.key === Qt.Key_F3) { root.changeLayout(); event.accepted = true }
            else if (event.key === Qt.Key_F10) { power("off"); event.accepted = true }
            else if (event.key === Qt.Key_F11) { power("reboot"); event.accepted = true }
        }

        StatusBar {
            id: status
            anchors { left: parent.left; right: parent.right; top: parent.top }
            title: "konsolos"
            info: sys
        }

        // Clock and date
        Column {
            id: clockBlock
            anchors { top: status.bottom; topMargin: 30; horizontalCenter: parent.horizontalCenter }
            spacing: 4
            Text {
                id: bigClock
                anchors.horizontalCenter: parent.horizontalCenter
                color: Theme.text
                font { family: Theme.mono; pixelSize: 56; bold: true; letterSpacing: -1 }
                text: Qt.formatTime(new Date(), "HH:mm")
            }
            Text {
                id: dateText
                anchors.horizontalCenter: parent.horizontalCenter
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 13 }
                text: new Date().toLocaleDateString(Qt.locale(), root.dateFormat)
                      + " · " + sys.hostName
            }
            Timer {
                interval: 5000; running: true; repeat: true
                onTriggered: {
                    bigClock.text = Qt.formatTime(new Date(), "HH:mm")
                    dateText.text = new Date().toLocaleDateString(Qt.locale(), root.dateFormat) + " · " + sys.hostName
                }
            }
        }

        // User cards
        ListView {
            id: users
            anchors { top: clockBlock.bottom; topMargin: 26; horizontalCenter: parent.horizontalCenter }
            width: Math.min(parent.width - 32, count * 166 - 12)
            height: 64
            orientation: ListView.Horizontal
            spacing: 12
            interactive: count > 4
            model: backend.users
            currentIndex: {
                for (var i = 0; i < backend.users.length; ++i)
                    if (backend.users[i].name === backend.lastUser) return i
                return 0
            }
            onCurrentIndexChanged: root.showPassword = false
            // Each user sees the login screen in the theme they use.
            property string shownUser: root.currentUser ? root.currentUser.name : ""
            onShownUserChanged: ThemeStore.showThemeOf(shownUser)
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: 154; height: 64
                radius: Theme.radius
                color: ListView.isCurrentItem ? Theme.panelActive : Theme.panel
                border.width: 2
                border.color: ListView.isCurrentItem ? Theme.accent : Theme.border
                Row {
                    anchors { fill: parent; margins: 12 }
                    spacing: 10
                    Rectangle {
                        width: 38; height: 38; radius: 19
                        anchors.verticalCenter: parent.verticalCenter
                        color: Theme.keycap
                        Text {
                            anchors.centerIn: parent
                            text: modelData.initials
                            color: Theme.accent
                            font { family: Theme.mono; pixelSize: 14; bold: true }
                        }
                    }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 82
                        Text {
                            width: parent.width; elide: Text.ElideRight
                            text: modelData.fullName
                            color: Theme.text
                            font { family: Theme.mono; pixelSize: 13; bold: true }
                        }
                        Text {
                            width: parent.width; elide: Text.ElideRight
                            text: modelData.name
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: { users.currentIndex = index; password.forceActiveFocus() }
                }
            }
        }

        // Password box: looks like a terminal prompt
        Rectangle {
            id: field
            anchors { top: users.bottom; topMargin: 20; horizontalCenter: parent.horizontalCenter }
            width: 360; height: 44
            radius: 10
            color: Theme.panel
            border.width: 2
            border.color: password.activeFocus ? Theme.accent : Theme.border

            Text {
                id: promptText
                anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
                text: root.question !== "" ? "?" : (root.currentUser ? root.currentUser.name + "@" + sys.hostName + " $" : "$")
                color: Theme.accent
                font { family: Theme.mono; pixelSize: 13; bold: true }
            }
            TextInput {
                id: password
                anchors { left: promptText.right; leftMargin: 10; right: layoutChip.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                echoMode: root.showPassword || root.visibleQuestion ? TextInput.Normal : TextInput.Password
                passwordCharacter: "•"
                color: Theme.text
                selectionColor: Theme.accent
                font { family: Theme.mono; pixelSize: 15 }
                focus: true
                clip: true
                enabled: !greetd.busy || root.question !== ""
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
                Keys.onLeftPressed: (event) => {
                    if (text.length === 0) { users.decrementCurrentIndex(); event.accepted = true }
                    else event.accepted = false
                }
                Keys.onRightPressed: (event) => {
                    if (text.length === 0) { users.incrementCurrentIndex(); event.accepted = true }
                    else event.accepted = false
                }
                Keys.onEscapePressed: { text = ""; if (greetd.busy) greetd.cancel(); root.question = "" }
            }
            Text {
                anchors { left: promptText.right; leftMargin: 10; right: layoutChip.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                visible: password.text.length === 0 && !password.inputMethodComposing
                elide: Text.ElideRight
                text: greetd.busy && root.question === "" ? qsTr("giriş yapılıyor…")
                      : root.question !== "" ? root.question
                      //: Placeholder of the password field
                      : qsTr("parola")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 13 }
            }

            // Keyboard layout chip: shows the current layout, a tap changes it.
            Rectangle {
                id: layoutChip
                anchors { right: eyeButton.left; rightMargin: 6; verticalCenter: parent.verticalCenter }
                width: layoutChipLabel.implicitWidth + 12
                height: layoutChipLabel.implicitHeight + 2
                radius: 5
                color: Theme.keycap
                opacity: password.enabled && backend.layouts.length > 1 ? 1.0 : 0.5

                Text {
                    id: layoutChipLabel
                    anchors.centerIn: parent
                    text: backend.layout.toUpperCase()
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 11; bold: true }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: root.changeLayout()
                }
            }

            // Button that shows or hides the password (eye icon)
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
                    onClicked: root.setPasswordShown(!root.showPassword)
                }
            }

            MouseArea { anchors.fill: parent; onClicked: password.forceActiveFocus(); z: -1 }
        }

        Text {
            anchors { top: field.bottom; topMargin: 12; horizontalCenter: parent.horizontalCenter }
            width: parent.width - 48
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: root.message
            color: root.messageIsError ? Theme.danger : Theme.muted
            font { family: Theme.mono; pixelSize: 12 }
        }

        HintBar {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            KeyHint { key: "◀▶"; label: qsTr("Kullanıcı") }
            KeyHint { key: "↵"; label: qsTr("Giriş"); round: true }
            KeyHint { key: "Esc"; label: qsTr("Temizle") }
            //: Show or hide the password
            KeyHint { key: "F2"; label: root.showPassword ? qsTr("Gizle") : qsTr("Göster") }
            trailing: [
                //: Shut the device down (power)
                KeyHint { key: "F10"; label: qsTr("Kapat") },
                //: Restart the device
                KeyHint { key: "F11"; label: qsTr("Yeniden") }
            ]
        }
    }
}
