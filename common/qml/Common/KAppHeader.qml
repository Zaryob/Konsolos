import QtQuick
import Konsolos.Common

// App header: colour strip, icon, title, framed tabs and a slot on the right.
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

            KIcon {
                id: appIcon
                anchors.verticalCenter: parent.verticalCenter
                visible: root.icon.length > 0 && appIcon.available
                name: root.icon
                color: root.appColor
                size: 18
            }

            // Unknown name: keep the old text drawing.
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.icon.length > 0 && !appIcon.available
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
            spacing: 4
            visible: root.tabs.length > 0

            KKeyChip {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.tabs.length > 1
                key: "L"
                TapHandler { margin: 8; onTapped: root.tabClicked((root.currentTab + root.tabs.length - 1) % root.tabs.length) }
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

                    anchors.verticalCenter: parent.verticalCenter
                    height: 24
                    width: tabContent.implicitWidth + 18
                    radius: 6
                    color: tab.active ? root.appTint : "transparent"
                    border.width: 1.5
                    border.color: tab.active ? root.appColor : "transparent"

                    Row {
                        id: tabContent
                        anchors.centerIn: parent
                        spacing: 7

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: tab.tabTitle
                            color: tab.active ? root.appColor : Theme.textSoft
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
                TapHandler { margin: 8; onTapped: root.tabClicked((root.currentTab + 1) % root.tabs.length) }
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
