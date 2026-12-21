import QtQuick
import QtQuick.Layouts
import Konsolos.Files
import Konsolos.Common

// Dosyalar işlem paneli; liste alanının altında açılır.
FocusScope {
    id: root

    property bool opened: false
    property string summary
    property string jobText
    property string speedText
    property double progress: 0
    property bool busy: false
    property var actions: []
    property int currentIndex: 0

    signal actionTriggered(int index)
    signal closeRequested()

    readonly property color appColor: Theme.appColor("files")
    readonly property color appTint: Theme.appTint("files")

    readonly property int columns: 2
    readonly property int cellSpacing: 6
    readonly property int cellWidth: Math.max(0, Math.floor((content.width
                                                             - (root.columns - 1) * root.cellSpacing)
                                                            / root.columns))
    readonly property bool showHints: root.cellWidth >= 150

    visible: opened
    height: content.implicitHeight + 20
    focus: opened

    onOpenedChanged: {
        if (root.opened) {
            root.currentIndex = root.firstEnabled(0)
            root.forceActiveFocus()
        }
    }

    onActionsChanged: {
        if (root.opened)
            root.currentIndex = root.firstEnabled(root.currentIndex)
    }

    function firstEnabled(from) {
        if (root.actions.length === 0)
            return 0
        for (var i = 0; i < root.actions.length; ++i) {
            var index = (from + i) % root.actions.length
            var action = root.actions[index]
            if (!action || action.enabled !== false)
                return index
        }
        return 0
    }

    function move(delta) {
        if (root.actions.length === 0)
            return
        var next = root.currentIndex
        for (var i = 0; i < root.actions.length; ++i) {
            next = (next + delta + root.actions.length) % root.actions.length
            var action = root.actions[next]
            if (!action || action.enabled !== false) {
                root.currentIndex = next
                return
            }
        }
    }

    function activate() {
        var action = root.actions[root.currentIndex]
        if (!action || action.enabled === false)
            return
        root.actionTriggered(root.currentIndex)
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Left) {
            root.move(-1)
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Right) {
            root.move(1)
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Up) {
            root.move(-root.columns)
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Down) {
            root.move(root.columns)
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            root.activate()
            event.accepted = true
            return
        }
        if (event.key === Qt.Key_Escape) {
            root.closeRequested()
            event.accepted = true
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.sheetBg

        Rectangle {
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: 2
            color: root.appColor
        }

        Column {
            id: content
            anchors {
                left: parent.left
                right: parent.right
                top: parent.top
                leftMargin: 10
                rightMargin: 10
                topMargin: 10
            }
            spacing: 8

            Text {
                width: parent.width
                text: root.summary
                color: Theme.text
                elide: Text.ElideMiddle
                font { family: Theme.mono; pixelSize: 12; bold: true }
            }

            RowLayout {
                width: parent.width
                spacing: 8
                visible: root.busy

                Text {
                    text: root.jobText
                    color: Theme.text
                    elide: Text.ElideRight
                    Layout.maximumWidth: 90
                    font { family: Theme.mono; pixelSize: 11 }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 5
                    radius: 2
                    color: Theme.border
                    clip: true

                    Rectangle {
                        width: parent.width * Math.max(0, Math.min(1, root.progress))
                        height: parent.height
                        color: root.appColor
                    }
                }

                Text {
                    text: Math.round(root.progress * 100) + "% · " + root.speedText
                    color: root.appColor
                    font { family: Theme.mono; pixelSize: 10 }
                }
            }

            Grid {
                width: parent.width
                columns: root.columns
                columnSpacing: root.cellSpacing
                rowSpacing: root.cellSpacing

                Repeater {
                    model: root.actions

                    delegate: Rectangle {
                        id: actionRow

                        required property int index
                        required property var modelData

                        readonly property bool active: index === root.currentIndex
                        readonly property bool enabledAction: !modelData || modelData.enabled !== false
                        readonly property bool danger: modelData && modelData.danger === true
                        readonly property string iconName: modelData && modelData.icon !== undefined ? String(modelData.icon) : ""
                        readonly property string labelText: modelData && modelData.label !== undefined ? String(modelData.label) : ""
                        readonly property string hintText: modelData && modelData.hint !== undefined ? String(modelData.hint) : ""

                        width: root.cellWidth
                        height: 44
                        radius: 8
                        color: actionRow.active ? root.appTint : Theme.panel
                        border.width: 2
                        border.color: actionRow.active ? (actionRow.danger ? Theme.danger : root.appColor)
                                                      : (actionRow.danger ? Theme.danger : Theme.border)
                        opacity: actionRow.enabledAction ? 1 : 0.45

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 6

                            KIcon {
                                visible: actionRow.iconName.length > 0
                                name: actionRow.iconName
                                size: 16
                                color: actionRow.danger ? Theme.danger
                                                        : (actionRow.active ? root.appColor : Theme.textSoft)
                            }

                            Text {
                                Layout.fillWidth: true
                                text: actionRow.labelText
                                color: actionRow.danger ? Theme.danger : Theme.text
                                elide: Text.ElideRight
                                font { family: Theme.mono; pixelSize: 11 }
                            }

                            Text {
                                visible: root.showHints && actionRow.hintText.length > 0
                                text: actionRow.hintText
                                color: Theme.muted
                                font { family: Theme.mono; pixelSize: 9 }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (!actionRow.enabledAction)
                                    return
                                root.currentIndex = actionRow.index
                                root.activate()
                            }
                        }
                    }
                }
            }
        }
    }
}
