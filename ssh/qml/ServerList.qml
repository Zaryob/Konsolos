import QtQuick
import QtQuick.Layouts
import Konsolos.Common

// SSH list: groups and recent sessions on the left, server cards and details on the right.
Item {
    id: page

    property var model: null
    property int currentIndex: 0
    property var detail: ({})

    signal activated(string alias)
    signal editRequested(string alias)

    readonly property string activeGroup: page.model ? String(page.model.group) : ""

    function refreshDetail() {
        if (!page.model || page.model.count === 0 || page.currentIndex < 0) {
            page.detail = ({})
            return
        }
        page.detail = page.model.get(page.currentIndex)
    }

    function clampSelection() {
        const count = page.model ? page.model.count : 0
        if (count === 0) {
            if (page.currentIndex !== -1)
                page.currentIndex = -1
            page.detail = ({})
            return
        }
        if (page.currentIndex < 0 || page.currentIndex >= count)
            page.currentIndex = 0
        page.refreshDetail()
    }

    function fieldValue(name) {
        const data = page.detail
        if (!data || data[name] === undefined || data[name] === null)
            return ""
        return String(data[name])
    }

    function stateColor(state) {
        if (state === "up")
            return Theme.ok
        if (state === "skipped")
            return Theme.accent
        if (state === "down")
            return Theme.muted
        return Theme.keycap
    }

    function secondaryText(state, lastUsed) {
        if (state === "down")
            return qsTr("ulaşılamıyor")
        return lastUsed
    }

    function identityText() {
        if (page.fieldValue("alias").length === 0)
            return "—"
        const kind = page.fieldValue("authKind")
        if (kind === "anahtar") {
            const path = page.fieldValue("identityFile")
            const name = path.split("/").pop()
            return (name.length > 0 ? name : path) + " · " + qsTr("parola istemez")
        }
        if (kind === "ajan")
            return qsTr("ssh-agent")
        return qsTr("parola")
    }

    function latencyText() {
        const state = page.fieldValue("state")
        if (state === "up") {
            const latency = page.detail && page.detail.latencyMs !== undefined ? page.detail.latencyMs : -1
            if (latency >= 0)
                return qsTr("%1 ms · ping").arg(latency)
        }
        if (state === "skipped")
            return qsTr("atlandı")
        if (state === "down")
            return qsTr("yanıt yok")
        return "—"
    }

    onCurrentIndexChanged: page.refreshDetail()

    Connections {
        target: page.model
        ignoreUnknownSignals: true
        function onCountChanged() { page.clampSelection() }
        function onModelReset() { page.clampSelection() }
        function onDataChanged() { page.refreshDetail() }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            id: side
            Layout.preferredWidth: 180
            Layout.fillHeight: true
            color: "transparent"
            clip: true

            Rectangle {
                anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
                width: 1
                color: Theme.divider
            }

            Column {
                id: sideColumn
                anchors { fill: parent; margins: 8 }
                spacing: 3

                Text {
                    leftPadding: 4
                    topPadding: 2
                    text: qsTr("GRUPLAR")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.6 }
                }

                Repeater {
                    model: page.model ? page.model.groups : []

                    delegate: Rectangle {
                        id: groupRow
                        required property int index
                        required property var modelData

                        readonly property bool current: index === 0
                            ? page.activeGroup.length === 0
                            : String(modelData.name) === page.activeGroup

                        width: sideColumn.width
                        height: 34
                        radius: 7
                        color: groupRow.current ? Theme.appTint("ssh") : "transparent"
                        border.width: 1
                        border.color: groupRow.current ? Theme.appColor("ssh") : "transparent"

                        Row {
                            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }

                            Text {
                                width: parent.width - groupCount.width
                                anchors.verticalCenter: parent.verticalCenter
                                text: String(groupRow.modelData.name)
                                elide: Text.ElideRight
                                color: groupRow.current ? Theme.text : Theme.textSoft
                                font { family: Theme.mono; pixelSize: 12; bold: groupRow.current }
                            }
                            Text {
                                id: groupCount
                                anchors.verticalCenter: parent.verticalCenter
                                text: String(groupRow.modelData.count)
                                color: groupRow.current ? Theme.appColor("ssh") : Theme.muted
                                font { family: Theme.mono; pixelSize: 11 }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (!page.model)
                                    return
                                page.model.group = groupRow.index === 0 ? "" : String(groupRow.modelData.name)
                            }
                        }
                    }
                }

                Text {
                    leftPadding: 4
                    topPadding: 8
                    text: qsTr("SON OTURUMLAR")
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 10; letterSpacing: 0.6 }
                }

                Repeater {
                    model: page.model ? page.model.recent : []

                    delegate: Item {
                        required property var modelData

                        width: sideColumn.width
                        height: 20

                        Text {
                            anchors { left: parent.left; leftMargin: 4; verticalCenter: parent.verticalCenter }
                            text: String(modelData.alias)
                            color: Theme.textSoft
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                        Text {
                            anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                            text: String(modelData.when)
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 10 }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (!page.model)
                                    return
                                const row = page.model.indexOfAlias(String(modelData.alias))
                                if (row < 0)
                                    return
                                page.currentIndex = row
                                page.activated(String(modelData.alias))
                            }
                        }
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors { fill: parent; margins: 8 }
                spacing: 6

                ListView {
                    id: cardList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 120
                    clip: true
                    spacing: 6
                    model: page.model
                    interactive: false
                    keyNavigationEnabled: true
                    boundsBehavior: Flickable.StopAtBounds

                    Binding {
                        target: cardList
                        property: "currentIndex"
                        value: page.currentIndex
                        when: cardList.currentIndex !== page.currentIndex
                        restoreMode: Binding.RestoreNone
                    }

                    delegate: Rectangle {
                        id: card
                        required property int index
                        required property string alias
                        required property string address
                        required property string authKind
                        required property string lastUsedText
                        required property string state

                        readonly property bool current: index === page.currentIndex

                        width: cardList.width
                        height: 46
                        radius: 9
                        color: card.current ? Theme.appTint("ssh") : Theme.panel
                        border.width: 2
                        border.color: card.current ? Theme.appColor("ssh") : Theme.border

                        RowLayout {
                            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                            spacing: 10

                            Rectangle {
                                Layout.alignment: Qt.AlignVCenter
                                Layout.preferredWidth: 8
                                Layout.preferredHeight: 8
                                radius: 4
                                color: page.stateColor(card.state)
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: card.alias
                                    elide: Text.ElideRight
                                    color: Theme.text
                                    font { family: Theme.mono; pixelSize: 14; bold: true }
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: card.address
                                    elide: Text.ElideRight
                                    color: Theme.muted
                                    font { family: Theme.mono; pixelSize: 11 }
                                }
                            }

                            ColumnLayout {
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 2

                                Text {
                                    Layout.alignment: Qt.AlignRight
                                    text: card.authKind === "anahtar" ? qsTr("anahtar")
                                          : card.authKind === "ajan" ? qsTr("ajan")
                                          : card.authKind === "parola" ? qsTr("parola") : card.authKind
                                    color: Theme.muted
                                    font { family: Theme.mono; pixelSize: 11 }
                                }
                                Text {
                                    Layout.alignment: Qt.AlignRight
                                    text: page.secondaryText(card.state, card.lastUsedText)
                                    color: card.state === "down" ? Theme.muted : Theme.muted
                                    font { family: Theme.mono; pixelSize: 11 }
                                }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                page.currentIndex = card.index
                                page.activated(card.alias)
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: cardList.count === 0
                        text: qsTr("Sunucu yok")
                        color: Theme.muted
                        font { family: Theme.mono; pixelSize: 12 }
                    }
                }

                Rectangle {
                    id: detailBox
                    Layout.fillWidth: true
                    Layout.preferredHeight: 96
                    radius: 9
                    color: Theme.bar
                    border.width: 1
                    border.color: Theme.border

                    GridLayout {
                        anchors { fill: parent; margins: 9 }
                        columns: 2
                        columnSpacing: 10
                        rowSpacing: 4

                        Text {
                            Layout.preferredWidth: 92
                            text: qsTr("Kimlik")
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: page.identityText()
                            elide: Text.ElideRight
                            color: Theme.textSoft
                            font { family: Theme.mono; pixelSize: 11 }
                        }

                        Text {
                            Layout.preferredWidth: 92
                            text: qsTr("Yönlendirme")
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: page.fieldValue("forwards").length > 0 ? page.fieldValue("forwards") : "—"
                            elide: Text.ElideRight
                            color: Theme.textSoft
                            font { family: Theme.mono; pixelSize: 11 }
                        }

                        Text {
                            Layout.preferredWidth: 92
                            text: qsTr("Açılışta")
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: page.fieldValue("remoteCommand").length > 0 ? page.fieldValue("remoteCommand") : "—"
                            elide: Text.ElideRight
                            color: Theme.textSoft
                            font { family: Theme.mono; pixelSize: 11 }
                        }

                        Text {
                            Layout.preferredWidth: 92
                            text: qsTr("Gecikme")
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: page.latencyText()
                            elide: Text.ElideRight
                            color: page.fieldValue("state") === "up" ? Theme.ok : Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                    }
                }
            }
        }
    }
}
