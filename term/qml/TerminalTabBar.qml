import QtQuick
import Konsolos.Common
import Konsolos.Terminal

// Tab bar: tabs, the new tab button and the section keys.
Rectangle {
    id: root
    property var tabs: null
    property bool showSectionKeys: true
    signal newTabRequested()
    signal tabClicked(int index)

    implicitHeight: 32
    color: Theme.bar

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: Theme.divider
    }

    // Tabs that do not fit scroll; the open one is always in view.
    Flickable {
        id: tabFlick
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom
                  right: root.showSectionKeys ? sectionKeys.left : parent.right; rightMargin: 6 }
        clip: true
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: tabRow.implicitWidth
        contentHeight: height

        readonly property int current: root.tabs !== null ? root.tabs.currentIndex : -1

        function showCurrent() {
            const tab = tabRepeater.itemAt(tabFlick.current)
            if (!tab || tabFlick.width <= 0)
                return
            tabRow.forceLayout()
            const end = Math.max(0, tabFlick.contentWidth - tabFlick.width)
            // The last tab brings the new tab button along.
            const right = tabFlick.current === tabRepeater.count - 1 ? tabFlick.contentWidth : tab.x + tab.width
            if (tab.x < tabFlick.contentX)
                tabFlick.contentX = tab.x
            else if (right > tabFlick.contentX + tabFlick.width)
                tabFlick.contentX = Math.min(end, right - tabFlick.width)
            else if (tabFlick.contentX > end)
                tabFlick.contentX = end
        }

        onCurrentChanged: Qt.callLater(tabFlick.showCurrent)
        onContentWidthChanged: Qt.callLater(tabFlick.showCurrent)
        onWidthChanged: Qt.callLater(tabFlick.showCurrent)

        Row {
            id: tabRow
            height: tabFlick.height
            spacing: 7

            Repeater {
                id: tabRepeater
                model: root.tabs
                delegate: Rectangle {
                    id: tabButton
                    required property int index
                    required property int number
                    required property string title
                    required property string sshHost
                    required property bool running
                    required property bool reconnecting
                    required property bool ended
                    readonly property bool activeTab: root.tabs !== null && root.tabs.currentIndex === index

                    height: 32
                    width: tabContent.implicitWidth + 24
                    color: tabButton.activeTab ? Theme.bg : "transparent"

                    Rectangle {
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        height: 2
                        color: tabButton.activeTab ? Theme.accent : "transparent"
                    }

                    Item {
                        anchors.fill: parent
                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.tabClicked(index)
                        }
                    }

                    Row {
                        id: tabContent
                        anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                        spacing: 6

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: tabButton.number
                            color: tabButton.activeTab ? Theme.accent : Theme.textDim
                            font { family: Theme.mono; pixelSize: 12; bold: true }
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, 180)
                            text: tabButton.title
                            elide: Text.ElideRight
                            color: tabButton.activeTab ? Theme.text : Theme.textDim
                            font { family: Theme.mono; pixelSize: 12 }
                        }
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 6
                            height: 6
                            radius: 3
                            visible: tabButton.sshHost !== ""
                            color: tabButton.reconnecting
                                   ? Theme.accent
                                   : (tabButton.running ? Theme.ok : Theme.muted)
                        }
                    }
                }
            }

            // The "+" button
            Item {
                width: 40
                height: 32

                Rectangle {
                    anchors.centerIn: parent
                    width: 12
                    height: 1.5
                    color: Theme.textDim
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: 1.5
                    height: 12
                    color: Theme.textDim
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: root.newTabRequested()
                }
            }
        }
    }

    Row {
        id: sectionKeys
        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
        spacing: 5
        visible: root.showSectionKeys

        Rectangle {
            width: keyL.implicitWidth + 12
            height: keyL.implicitHeight + 2
            radius: 5
            color: Theme.keycap
            Text {
                id: keyL
                anchors.centerIn: parent
                text: "L"
                color: Theme.text
                font { family: Theme.mono; pixelSize: 11; bold: true }
            }
        }
        Rectangle {
            width: keyR.implicitWidth + 12
            height: keyR.implicitHeight + 2
            radius: 5
            color: Theme.keycap
            Text {
                id: keyR
                anchors.centerIn: parent
                text: "R"
                color: Theme.text
                font { family: Theme.mono; pixelSize: 11; bold: true }
            }
        }
    }
}
