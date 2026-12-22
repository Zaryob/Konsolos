import QtQuick
import QtQuick.Shapes
import Konsolos.Common
import Konsolos.Pins

// The 40-pin header on the left, the selected pin on the right.
// Keys: ✛ pin, A watch / toggle level, Y direction (asks first), X pull.
FocusScope {
    id: root

    required property PinBoard board
    property int cursor: 10          // index into board.pins (physical - 1)
    property bool confirmOutput: false

    readonly property var pin: board.pins[cursor] || ({})
    readonly property var sel: board.selected
    readonly property color inColor: Theme.ok
    readonly property color outColor: Theme.orange

    function pinColor(p) {
        if (p.kind === "3v3") return Theme.yellow
        if (p.kind === "5v") return Theme.danger
        if (p.kind === "gnd") return Theme.inactive
        if (p.locked) return Theme.faint
        return p.output ? root.outColor : root.inColor
    }

    function select(index) {
        root.cursor = Math.max(0, Math.min(39, index))
        const p = board.pins[root.cursor]
        if (p && p.gpio >= 0)
            board.selectedGpio = p.gpio
    }

    function handleKey(event) {
        if (root.confirmOutput) {
            if (event.key === Qt.Key_A || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                board.setOutput(sel.gpio, true)
                root.confirmOutput = false
            } else if (event.key === Qt.Key_B || event.key === Qt.Key_Escape) {
                root.confirmOutput = false
            }
            event.accepted = true
            return true
        }
        switch (event.key) {
        case Qt.Key_Up: select(cursor - 2); break
        case Qt.Key_Down: select(cursor + 2); break
        case Qt.Key_Left: if (cursor % 2 === 1) select(cursor - 1); break
        case Qt.Key_Right: if (cursor % 2 === 0) select(cursor + 1); break
        case Qt.Key_A:
        case Qt.Key_Return:     // the shell passes the A button on as Enter
        case Qt.Key_Enter:
            if (pin.gpio === undefined || pin.gpio < 0 || pin.locked) break
            if (sel.watched && sel.output) board.setValue(sel.gpio, !sel.high)
            else board.watch(sel.gpio, !sel.watched)
            break
        case Qt.Key_Y:
            if (pin.gpio === undefined || pin.gpio < 0 || pin.locked) break
            if (sel.watched && sel.output) board.setOutput(sel.gpio, false)
            else root.confirmOutput = true
            break
        case Qt.Key_X: {
            if (!sel.watched || sel.output) break
            const next = { "none": "up", "up": "down", "down": "none" }
            board.setBias(sel.gpio, next[sel.bias] || "up")
            break
        }
        default:
            return false
        }
        event.accepted = true
        return true
    }

    Keys.onPressed: (event) => root.handleKey(event)
    Component.onCompleted: select(cursor)

    // Header map
    Rectangle {
        id: map
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: 8 }
        width: parent.width * 0.48
        radius: 8
        color: Theme.panel
        border.color: Theme.border

        Column {
            anchors.centerIn: parent
            spacing: 1
            Repeater {
                model: 20
                delegate: Row {
                    required property int index
                    spacing: 6
                    Repeater {
                        model: 2
                        delegate: Item {
                            id: cell
                            required property int index
                            readonly property int pinIndex: parent.index * 2 + index
                            readonly property var p: root.board.pins[pinIndex] || ({})
                            readonly property bool isLeft: index === 0
                            readonly property bool current: root.cursor === pinIndex
                            width: 130
                            height: 18

                            Text {
                                anchors { verticalCenter: parent.verticalCenter
                                          right: cell.isLeft ? dot.left : undefined; rightMargin: 6
                                          left: cell.isLeft ? undefined : dot.right; leftMargin: 6 }
                                text: {
                                    const p = cell.p
                                    let t = p.gpio >= 0 ? "GPIO" + p.gpio : (p.kind === "gnd" ? "GND" : p.kind === "3v3" ? "3V3" : "5V")
                                    if (p.alt) t = cell.isLeft ? t + " " + p.alt : t + " " + p.alt
                                    if (p.watched) t = cell.isLeft ? (p.high ? "1 " : "0 ") + t : t + (p.high ? " 1" : " 0")
                                    return t
                                }
                                color: cell.p.locked ? Theme.muted
                                     : cell.p.kind === "3v3" ? Theme.yellow
                                     : cell.p.kind === "5v" ? Theme.danger
                                     : cell.current ? Theme.text : Theme.textSoft
                                font { family: Theme.mono; pixelSize: 10; weight: cell.current ? Font.Bold : Font.Normal }
                            }
                            Rectangle {
                                id: dot
                                anchors { verticalCenter: parent.verticalCenter
                                          right: cell.isLeft ? parent.right : undefined
                                          left: cell.isLeft ? undefined : parent.left }
                                width: 16; height: 16; radius: 8
                                color: cell.p.watched ? root.pinColor(cell.p) : Qt.darker(root.pinColor(cell.p), 1.6)
                                border.width: cell.current ? 2 : 0
                                border.color: Theme.text
                                Text {
                                    anchors.centerIn: parent
                                    text: cell.p.physical || ""
                                    color: Theme.bg
                                    font { family: Theme.mono; pixelSize: 8; weight: Font.Bold }
                                }
                            }
                            TapHandler { onTapped: root.select(cell.pinIndex) }
                        }
                    }
                }
            }
        }
    }

    // Selected pin
    Rectangle {
        anchors { left: map.right; right: parent.right; top: parent.top; bottom: parent.bottom; margins: 8 }
        radius: 8
        color: Theme.panel
        border.color: Theme.border

        Column {
            anchors { fill: parent; margins: 12 }
            spacing: 8

            Row {
                spacing: 8
                Text {
                    text: root.pin.gpio >= 0 ? "GPIO" + root.pin.gpio : (root.pin.kind || "").toUpperCase()
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 16; weight: Font.Bold }
                }
                Text {
                    anchors.baseline: parent.children[0].baseline
                    text: qsTr("pin %1").arg(root.pin.physical || "")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 11 }
                }
            }

            Text {
                visible: root.pin.gpio >= 0 && root.pin.locked
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("Cihazın kullanımında (%1); bu panel dokunmaz.")
                        .arg(root.sel.funcName || root.sel.consumer || qsTr("ayrılmış"))
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }

            Row {
                visible: root.pin.gpio >= 0 && !root.pin.locked
                spacing: 10
                Text {
                    text: root.sel.watched ? (root.sel.high ? "1" : "0") : "–"
                    color: root.sel.output ? root.outColor : root.inColor
                    font { family: Theme.mono; pixelSize: 26; weight: Font.Bold }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: !root.sel.watched ? qsTr("izlenmiyor") : root.sel.high ? qsTr("YÜKSEK") : qsTr("DÜŞÜK")
                    color: root.sel.output ? root.outColor : root.inColor
                    font { family: Theme.mono; pixelSize: 12; weight: Font.Bold }
                }
            }

            // Last two seconds
            Shape {
                id: graph
                visible: root.sel.watched === true
                width: parent.width
                height: 40
                readonly property var pts: root.board.trace
                ShapePath {
                    strokeColor: root.sel.output ? root.outColor : root.inColor
                    strokeWidth: 2
                    fillColor: "transparent"
                    PathPolyline {
                        path: {
                            const out = []
                            const pts = graph.pts
                            const w = graph.width, h = graph.height
                            for (let i = 0; i < pts.length; ++i) {
                                const x = pts[i].x * w, y = pts[i].v ? 4 : h - 4
                                if (out.length > 0) out.push(Qt.point(x, out[out.length - 1].y))
                                out.push(Qt.point(x, y))
                            }
                            return out
                        }
                    }
                }
            }

            Repeater {
                model: root.pin.gpio >= 0 && !root.pin.locked ? [
                    { k: qsTr("Yön"), v: root.sel.output ? qsTr("Çıkış") : qsTr("Giriş") },
                    { k: qsTr("Çekme"), v: !root.sel.watched || root.sel.output ? "—"
                         : root.sel.bias === "up" ? qsTr("Yukarı") : root.sel.bias === "down" ? qsTr("Aşağı") : qsTr("Yok") },
                    { k: qsTr("Kenar sayacı"), v: String(root.sel.edges || 0) }
                ] : []
                delegate: Item {
                    required property var modelData
                    width: parent.width
                    height: 24
                    Text { anchors.verticalCenter: parent.verticalCenter; text: parent.modelData.k; color: Theme.textSoft
                           font { family: Theme.mono; pixelSize: 12 } }
                    Text { anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                           text: parent.modelData.v
                           color: Theme.text; font { family: Theme.mono; pixelSize: 12; weight: Font.Bold } }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.divider }
                }
            }

            Text {
                width: parent.width
                visible: root.board.lastError.length > 0
                wrapMode: Text.Wrap
                text: root.board.lastError
                color: Theme.danger
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 10 }
            height: warn.implicitHeight + 16
            radius: 6
            color: Theme.appTint("pins")
            border.color: root.outColor
            visible: root.pin.gpio >= 0 && !root.pin.locked
            Text {
                id: warn
                anchors { fill: parent; margins: 8 }
                wrapMode: Text.Wrap
                text: qsTr("Çıkışa alınca pin 3,3 V sürer. Bağlı devreyi kontrol et; geçiş onay ister.")
                color: Theme.warnText
                font { family: Theme.mono; pixelSize: 10 }
            }
        }
    }

    // Confirmation before driving a pin
    Rectangle {
        anchors.fill: parent
        visible: root.confirmOutput
        color: Theme.scrim
        Rectangle {
            anchors.centerIn: parent
            width: 360
            height: 128
            radius: 10
            color: Theme.sheetBg
            border.color: root.outColor
            Column {
                anchors { fill: parent; margins: 14 }
                spacing: 10
                Text {
                    text: qsTr("GPIO%1 çıkışa alınsın mı?").arg(root.sel.gpio)
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 14; weight: Font.Bold }
                }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("Pin düşük seviyeyle başlar; A ile 3,3 V'a çekilir. Panelden çıkınca yeniden giriş olur.")
                    color: Theme.textSoft
                    font { family: Theme.mono; pixelSize: 11 }
                }
                Text {
                    text: qsTr("A Evet    B Hayır")
                    color: root.outColor
                    font { family: Theme.mono; pixelSize: 12; weight: Font.Bold }
                }
            }
        }
    }
}
