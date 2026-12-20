import QtQuick
import PT35

// App header: colour strip, title, numbered tabs and a trailing slot.
Rectangle {
    id: root

    property string kind: "terminal"
    property string title
    property string icon
    property var tabs: []
    property int currentTab: 0
    property bool canAdd: false

    property alias trailing: trailingRow.data

    signal tabClicked(int index)
    signal addRequested()

    readonly property color appColor: Theme.appColor(root.kind)
    readonly property color appTint: Theme.appTint(root.kind)

    implicitHeight: Theme.appHeaderHeight
    height: Theme.appHeaderHeight
    color: Theme.bg
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: root.appTint }
        GradientStop { position: 0.34; color: Theme.bg }
        GradientStop { position: 1; color: Theme.bg }
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: Theme.divider
    }

    Item {
        id: content
        anchors { fill: parent; leftMargin: 12; rightMargin: 12 }

        Row {
            id: heading
            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
            spacing: 10

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 4; height: 22; radius: 2
                color: root.appColor
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.icon.length > 0
                text: root.icon
                color: root.appColor
                font { family: Theme.mono; pixelSize: 16 }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.title.length > 0
                text: root.title
                color: Theme.text
                font { family: Theme.mono; pixelSize: 16; bold: true }
            }
        }

        Row {
            id: tabRow
            anchors { left: heading.right; leftMargin: 12; verticalCenter: parent.verticalCenter }
            spacing: 2
            visible: root.tabs.length > 0

            KKeyChip {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.tabs.length > 1
                key: "L"
            }

            Repeater {
                model: root.tabs
                delegate: Rectangle {
                    id: tab
                    required property int index
                    required property var modelData

                    readonly property bool active: index === root.currentTab
                    readonly property string tabTitle: modelData && modelData.title !== undefined ? String(modelData.title) : ""
                    readonly property string tabBadge: modelData && modelData.badge !== undefined ? String(modelData.badge) : ""
                    readonly property bool tabDot: modelData && modelData.dot === true

                    height: root.height
                    width: tabContent.implicitWidth + 24
                    color: tab.active ? root.appTint : "transparent"

                    Rectangle {
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        height: 2
                        color: tab.active ? root.appColor : "transparent"
                    }

                    Row {
                        id: tabContent
                        anchors.centerIn: parent
                        spacing: 7

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: String(tab.index + 1)
                            color: tab.active ? root.appColor : Theme.muted
                            font { family: Theme.mono; pixelSize: 11; bold: tab.active }
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: tab.tabTitle
                            color: tab.active ? Theme.text : Theme.textDim
                            font { family: Theme.mono; pixelSize: 12; bold: tab.active }
                        }
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: tab.tabDot
                            width: 6; height: 6; radius: 3
                            color: Theme.ok
                        }
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: tab.tabBadge.length > 0
                            width: badgeLabel.implicitWidth + 12
                            height: 16
                            radius: 5
                            color: Theme.chipBg
                            Text {
                                id: badgeLabel
                                anchors.centerIn: parent
                                text: tab.tabBadge
                                color: Theme.chipText
                                font { family: Theme.mono; pixelSize: 10 }
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.tabClicked(tab.index)
                    }
                }
            }

            KKeyChip {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.tabs.length > 1
                key: "R"
            }

            Item {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.canAdd
                width: 32; height: 28
                Text {
                    anchors.centerIn: parent
                    text: "+"
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 16; bold: true }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: root.addRequested()
                }
            }
        }

        Row {
            id: trailingRow
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 8
        }
    }
}
