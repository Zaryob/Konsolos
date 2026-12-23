import QtQuick
import Konsolos.Common
import Konsolos.Assistant

// The assistant panel ("Kâtip") at the bottom of the screen. It never runs
// anything: a suggestion is typed on the command line and Enter stays with
// the user.
//
// In the terminal the model explains the last command. On any other screen
// (topic is set) ScreenFacts looks at the device first and its finding is
// shown at once; the model is only asked when the user types a question.
//
// Focus has two places: the question field (letters type) and the answer
// (A inserts, Y copies, Tab asks for another suggestion, B closes). The game
// buttons send the same key codes as letters, hence the split. The panel opens on
// the answer side, so that B closes it at once; X or typing goes to the question.
FocusScope {
    id: root

    required property Assistant assistant
    // TerminalSession of the current tab (lastCommand, lastExitCode, lastOutput()).
    property var session: null
    // {kind, subject, title, screen}: the screen the panel was opened on; null in the terminal.
    // action says what A does with the answer:
    //   "type" (or missing)  a command for the command line
    //   "open"               the id of one of choices [{id, name, hint, title, about}]
    //   "search"             words to search the store with
    // greeting: shown instead of looking at the device.
    property var topic: null
    readonly property string topicAction: root.topic && root.topic.action ? root.topic.action : "type"
    // A question on the home screen may also be answered with a command, or just answered.
    readonly property string action: root.asked && root.hasAnswer ? root.assistant.answerAction : root.topicAction
    readonly property bool looks: root.aboutScreen && !root.topic.greeting
    readonly property bool aboutScreen: topic !== null
    property bool asked: false           // the answer of the model is shown, not the finding
    property int suggestion: 0           // which of the commands of the screen
    property string modelLabel: "Qwen3 1.7B"

    readonly property var suggestions: root.aboutScreen ? facts.commands : []
    readonly property var picked: root.suggestions.length > 0
                                  ? root.suggestions[Math.min(root.suggestion, root.suggestions.length - 1)] : null
    // After an answer without a command there is nothing to type.
    readonly property string command: root.aboutScreen && !root.asked ? (root.picked ? root.picked.command : "")
                                                                      : root.assistant.lastError.length > 0 ? "" : root.assistant.command
    readonly property bool dangerous: root.action === "type" && root.command.length > 0 && root.assistant.isDangerous(root.command)
    readonly property string about: {
        const known = root.suggestions.find((s) => s.command === root.command)
        return known ? known.about : ""
    }

    readonly property string insertLabel: root.action === "open" ? qsTr("Aç")
                                         : root.action === "search" ? qsTr("Ara")
                                         : root.aboutScreen ? qsTr("Terminale yaz") : qsTr("Satıra yaz")
    // The command as it is shown.
    readonly property string commandText: {
        if (root.action === "open") {
            const choice = root.topic.choices.find((c) => c.id === root.command)
            return choice ? choice.title : ""
        }
        return root.action === "search" ? root.command : "$ " + root.command
    }
    readonly property string finding: root.looks ? facts.finding : root.aboutScreen ? root.topic.greeting : ""

    signal closeRequested()
    signal insertRequested(string text)
    signal openRequested(string id)
    signal searchRequested(string words)

    readonly property color tone: Theme.pink
    readonly property bool busy: root.aboutScreen && !root.asked ? facts.busy : modelBusy
    readonly property bool modelBusy: assistant.state === Assistant.Loading
                                 || assistant.state === Assistant.Thinking
                                 || (assistant.state === Assistant.Blocked && assistant.blockReason === "hot")
    readonly property bool hasAnswer: assistant.explanation.length > 0 || assistant.command.length > 0
    readonly property bool hasContent: root.aboutScreen && !root.asked ? root.finding.length > 0 : root.hasAnswer
    property string lastQuestion: ""
    property int historyIndex: -1

    readonly property string stateText: {
        switch (assistant.state) {
        case Assistant.Unavailable: return qsTr("kurulu değil")
        case Assistant.Sleeping: return qsTr("uyku")
        case Assistant.Loading: return qsTr("yükleniyor…")
        case Assistant.Ready: return qsTr("hazır")
        case Assistant.Thinking: return qsTr("düşünüyor…")
        case Assistant.Blocked:
            if (assistant.blockReason === "game") return qsTr("oyunda kapalı")
            if (assistant.blockReason === "battery") return qsTr("pil az")
            if (assistant.blockReason === "video") return qsTr("video oynarken kapalı")
            return qsTr("soğuması bekleniyor")
        }
        return ""
    }

    function open() {
        if (root.aboutScreen) {
            root.look()
            return
        }
        answerArea.forceActiveFocus()
    }

    function writeQuestion() {
        question.forceActiveFocus()
        question.selectAll()
    }

    // Reads the device again and shows the finding. The answer has the focus, so that A types
    // the command and B closes; any other letter begins a question.
    function look() {
        root.asked = false
        root.waitingQuestion = ""
        root.suggestion = 0
        if (!root.looks) {
            answerArea.forceActiveFocus()
            return
        }
        facts.collect(root.topic.kind, root.topic.subject || "", root.topic.details || {})
        answerArea.forceActiveFocus()
    }

    ScreenFacts { id: facts }

    function ask(text) {
        lastQuestion = text
        historyIndex = -1
        if (root.aboutScreen) {
            if (text.trim().length === 0) {
                root.look()
                return
            }
            if (facts.busy) {
                root.waitingQuestion = text
                return
            }
            root.asked = true
            if (root.topicAction !== "type") {
                root.assistant.ask({
                    task: root.topicAction === "open" ? "choose" : "search",
                    question: text,
                    choices: root.topic.choices || [],
                    language: Qt.locale().name
                })
                return
            }
            if (facts.lines.length > 0) {
                root.assistant.ask({ task: "guide", question: text, app: root.topic.title, lines: facts.lines,
                                     language: Qt.locale().name })
                return
            }
            root.assistant.ask({
                question: text,
                screen: root.topic.screen,
                finding: facts.finding,
                facts: facts.facts,
                commands: facts.commands.map((c) => c.command),
                language: Qt.locale().name
            })
            return
        }
        const s = root.session
        root.assistant.ask({
            question: text,
            lastCommand: s ? s.lastCommand : "",
            exitCode: s ? s.lastExitCode : 0,
            output: s ? s.lastOutput(40) : "",
            cwd: s ? s.displayCwd : "",
            // The locale installTranslations() chose for the interface.
            language: Qt.locale().name
        })
    }

    function askAnother() {
        if (root.aboutScreen) {
            // The commands of a screen are a fixed list; no need to ask the model.
            if (root.suggestions.length > 0) {
                const at = root.suggestions.findIndex((s) => s.command === root.command)
                root.suggestion = (at + 1) % root.suggestions.length
                root.asked = false
            }
            return
        }
        ask((lastQuestion.length > 0 ? lastQuestion + "\n" : "")
            + "Give a different suggestion than: " + root.assistant.command)
    }

    function insertCommand() {
        if (root.busy || root.command.length === 0)
            return
        if (root.action === "open") root.openRequested(root.command)
        else if (root.action === "search") root.searchRequested(root.command)
        else root.insertRequested(root.command)
    }

    function copyCommand() {
        if (root.busy || root.command.length === 0)
            return
        clip.text = root.command
        clip.selectAll()
        clip.copy()
        copied.restart()
    }

    function historyStep(delta) {
        const h = root.assistant.history
        if (h.length === 0)
            return
        historyIndex = Math.max(-1, Math.min(h.length - 1, historyIndex + delta))
        question.text = historyIndex < 0 ? "" : h[historyIndex]
        question.cursorPosition = question.text.length
    }

    // Grows for a long answer about a screen; the terminal keeps its size, or its lines would move.
    implicitHeight: root.aboutScreen
                    ? Math.max(268, body.y + body.implicitHeight + footer.implicitHeight + hints.height + 14) : 268

    Connections {
        target: root.assistant
        // A fresh answer takes the focus so A/Y work right away, but not from a question that is
        // being typed: the letters after it would act as buttons.
        function onAnswerChanged() {
            if (root.visible && root.hasAnswer && !question.activeFocus) answerArea.forceActiveFocus()
        }
    }

    // A question sent while the device was still being read.
    property string waitingQuestion: ""
    Connections {
        target: facts
        function onBusyChanged() {
            if (facts.busy || root.waitingQuestion.length === 0)
                return
            const text = root.waitingQuestion
            root.waitingQuestion = ""
            root.ask(text)
        }
    }

    // The question has been sent: letters are buttons again, and the next one starts afresh.
    function submit() {
        root.ask(question.text)
        answerArea.forceActiveFocus()
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.sheetBg
        border.color: root.tone
        border.width: 1
        radius: 10
        // Square bottom corners: the panel sits on the screen edge.
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 12
            color: Theme.sheetBg
        }
    }

    Column {
        id: body
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 8

        // Title row
        Row {
            spacing: 8
            KIcon { name: "pen"; size: 16; color: root.tone; anchors.verticalCenter: parent.verticalCenter }
            Text {
                text: qsTr("Kâtip")
                color: root.tone
                font { family: Theme.mono; pixelSize: 14; weight: Font.Bold }
                anchors.verticalCenter: parent.verticalCenter
            }
            Repeater {
                model: [qsTr("yerel · %1").arg(root.modelLabel), root.stateText]
                delegate: Rectangle {
                    required property string modelData
                    anchors.verticalCenter: parent.verticalCenter
                    height: 18
                    width: chipText.implicitWidth + 12
                    radius: 4
                    color: Theme.keycap
                    Text {
                        id: chipText
                        anchors.centerIn: parent
                        text: parent.modelData
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                }
            }
        }

        // Question field
        Rectangle {
            width: parent.width
            height: 34
            radius: 6
            color: Theme.bg
            border.color: question.activeFocus ? root.tone : Theme.border
            border.width: 1

            Text {
                id: prompt
                anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                text: "›"
                color: root.tone
                font { family: Theme.mono; pixelSize: 14; weight: Font.Bold }
            }
            TextInput {
                id: question
                anchors { left: prompt.right; leftMargin: 8; right: contextLabel.left; rightMargin: 8
                          verticalCenter: parent.verticalCenter }
                color: Theme.text
                font { family: Theme.mono; pixelSize: 13 }
                clip: true
                focus: true
                selectByMouse: true

                Text {
                    anchors.fill: parent
                    visible: question.text.length === 0
                    text: root.topic && root.topic.example ? root.topic.example
                          : root.aboutScreen ? qsTr("soru sor, ör. neden yavaş?") : qsTr("son hatayı açıkla")
                    color: Theme.muted
                    font: question.font
                    verticalAlignment: Text.AlignVCenter
                }

                Keys.onPressed: (event) => {
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        root.submit()
                        event.accepted = true
                    } else if (event.key === Qt.Key_Escape) {
                        root.closeRequested()
                        event.accepted = true
                    } else if (event.key === Qt.Key_Up) {
                        root.historyStep(1)
                        event.accepted = true
                    } else if (event.key === Qt.Key_Down) {
                        if (root.historyIndex < 0)
                            answerArea.forceActiveFocus()
                        else
                            root.historyStep(-1)
                        event.accepted = true
                    }
                }
            }
            Text {
                id: contextLabel
                anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                width: Math.min(implicitWidth, 230)
                elide: Text.ElideMiddle
                text: root.aboutScreen ? qsTr("bağlam: %1").arg(root.topic.title) : qsTr("bağlam: son komut + çıktı")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        // Answer
        FocusScope {
            id: answerArea
            width: parent.width
            height: answerColumn.implicitHeight
            // The shell passes every letter on, L and R too: any of them can begin a question.
            readonly property bool acceptsText: true

            function startQuestion(letter) {
                question.forceActiveFocus()
                question.text = letter
                question.cursorPosition = letter.length
            }

            Keys.onPressed: (event) => {
                // Without a command, A and Y have nothing to do.
                if (root.command.length === 0 && !root.busy && event.modifiers === Qt.NoModifier
                        && (event.key === Qt.Key_A || event.key === Qt.Key_Y)) {
                    answerArea.startQuestion(event.text)
                    event.accepted = true
                    return
                }
                switch (event.key) {
                case Qt.Key_Return:
                case Qt.Key_Enter:
                    // In the terminal there is nothing yet: explain the last command.
                    if (!root.aboutScreen && !root.hasAnswer) root.ask(question.text)
                    else root.insertCommand()
                    break
                case Qt.Key_A:
                    root.insertCommand(); break
                case Qt.Key_Y:
                    root.copyCommand(); break
                case Qt.Key_Tab:
                    root.askAnother(); break
                case Qt.Key_B:
                case Qt.Key_Escape:
                    root.closeRequested(); break
                case Qt.Key_Up:
                    question.forceActiveFocus(); break
                case Qt.Key_X:
                    root.writeQuestion(); break
                default:
                    // Typing goes back to the question field.
                    if (event.text.length > 0 && event.modifiers === Qt.NoModifier) {
                        answerArea.startQuestion(event.text)
                        break
                    }
                    return
                }
                event.accepted = true
            }

            Column {
                id: answerColumn
                width: parent.width
                spacing: 8

                Text {
                    width: parent.width
                    visible: text.length > 0
                    text: root.aboutScreen && !root.asked ? (facts.busy ? qsTr("Cihaza bakılıyor…") : root.finding)
                         : root.assistant.lastError.length > 0 ? root.assistant.lastError
                         : root.busy ? (root.assistant.state === Assistant.Loading
                                        ? qsTr("Model yükleniyor; ilk yanıt birkaç saniye sürer.")
                                        : root.assistant.state === Assistant.Thinking ? qsTr("Düşünüyor…")
                                        : qsTr("İşlemci sıcak; biraz soğuması bekleniyor."))
                         : root.assistant.explanation
                    color: root.busy ? Theme.muted
                          : root.assistant.lastError.length > 0 && (root.asked || !root.aboutScreen) ? Theme.danger : Theme.text
                    wrapMode: Text.Wrap
                    maximumLineCount: root.aboutScreen ? 5 : 4
                    elide: Text.ElideRight
                    font { family: Theme.mono; pixelSize: 13 }
                }

                Rectangle {
                    width: parent.width
                    height: 40
                    visible: !root.busy && root.command.length > 0
                    radius: 6
                    color: Theme.bg
                    border.width: 1
                    border.color: root.dangerous ? Theme.danger
                                : answerArea.activeFocus ? root.tone : Theme.border

                    Text {
                        anchors { left: parent.left; leftMargin: 10; right: buttons.left; rightMargin: 8
                                  verticalCenter: parent.verticalCenter }
                        text: root.commandText
                        elide: Text.ElideRight
                        color: root.dangerous ? Theme.danger : Theme.accent
                        font { family: Theme.mono; pixelSize: 13 }
                    }
                    Row {
                        id: buttons
                        anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                        spacing: 6
                        Repeater {
                            model: root.action === "open" ? [{ key: "A", label: root.insertLabel, main: true }] : [
                                { key: "A", label: root.insertLabel, main: true },
                                { key: "Y", label: copied.running ? qsTr("Kopyalandı") : qsTr("Kopyala"), main: false }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                height: 28
                                width: btnRow.implicitWidth + 16
                                radius: 6
                                color: modelData.main ? root.tone : Theme.keycap
                                Row {
                                    id: btnRow
                                    anchors.centerIn: parent
                                    spacing: 6
                                    KKeyChip { key: parent.parent.modelData.key; anchors.verticalCenter: parent.verticalCenter }
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: parent.parent.modelData.label
                                        color: parent.parent.modelData.main ? Theme.ink : Theme.text
                                        font { family: Theme.mono; pixelSize: 12; weight: Font.DemiBold }
                                    }
                                }
                                TapHandler {
                                    onTapped: parent.modelData.main ? root.insertCommand() : root.copyCommand()
                                }
                            }
                        }
                    }
                }

                Text {
                    width: parent.width
                    visible: !root.busy && root.dangerous
                    text: qsTr("Dikkat: bu komut sistemi değiştirebilir ya da veri silebilir.")
                    color: Theme.danger
                    font { family: Theme.mono; pixelSize: 11 }
                }

                Item {
                    width: parent.width
                    height: basisText.implicitHeight
                    visible: !root.busy && (root.aboutScreen ? root.about.length > 0 || root.asked : root.hasAnswer)
                             && root.action === "type"
                    Text {
                        id: basisText
                        // The model can return a long text here; keep clear of the time.
                        anchors { left: parent.left; right: responseText.left; rightMargin: 12 }
                        maximumLineCount: 1
                        elide: Text.ElideRight
                        visible: root.aboutScreen || root.assistant.basis.length > 0
                        text: root.aboutScreen && (root.about.length > 0 || !root.asked || root.assistant.basis.length === 0)
                              ? root.about : qsTr("dayanak: %1").arg(root.assistant.basis.length > 0 ? root.assistant.basis : "—")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                    Text {
                        id: responseText
                        anchors.right: parent.right
                        // Answered without the model: there was nothing to wait for.
                        visible: (root.asked || !root.aboutScreen) && root.assistant.responseMs > 0
                        text: qsTr("yanıt %1 sn").arg((root.assistant.responseMs / 1000).toLocaleString(Qt.locale(), "f", 1))
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 11 }
                    }
                }
            }
        }
    }

    Text {
        id: footer
        anchors { left: parent.left; leftMargin: 12; bottom: hints.top; bottomMargin: 6 }
        text: root.action !== "type" ? ""
                               : root.aboutScreen ? qsTr("Kâtip komut çalıştırmaz; terminale yazar, Enter'a sen basarsın.")
                               : qsTr("Kâtip komut çalıştırmaz; satıra yazar, Enter'a sen basarsın.")
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 11 }
    }

    KHintBar {
        id: hints
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        // While a question is typed, A, B, X and Y are letters.
        model: question.activeFocus ? [
            { key: "Enter", label: qsTr("Sor") },
            { key: "↑", label: qsTr("Geçmiş") },
            { key: "↓", label: qsTr("Yanıta dön") },
            { key: "Esc", label: qsTr("Kapat"), trailing: true }
        ] : root.action !== "type" ? [
            { key: "X", label: qsTr("Soru yaz") },
            { key: "A", label: root.insertLabel, accent: true },
            { key: "B", label: qsTr("Kapat"), trailing: true }
        ].filter((hint) => hint.key !== "A" || root.command.length > 0) : !root.aboutScreen && !root.hasAnswer ? [
            { key: "Enter", label: qsTr("Son komutu açıkla") },
            { key: "X", label: qsTr("Soru yaz") },
            { key: "B", label: qsTr("Kapat"), trailing: true }
        ] : root.command.length === 0 ? [
            { key: "X", label: qsTr("Soru yaz") },
            { key: "B", label: qsTr("Kapat"), trailing: true }
        ] : [
            { key: "A", label: root.insertLabel, accent: true },
            { key: "Y", label: qsTr("Kopyala") },
            { key: "X", label: qsTr("Soru yaz") },
            { key: "Tab", label: qsTr("Diğer öneri") },
            { key: "B", label: qsTr("Kapat"), trailing: true }
        ]
    }

    // Clipboard through a hidden text field; QML has no clipboard API.
    TextEdit { id: clip; visible: false }
    Timer { id: copied; interval: 1500 }
}
