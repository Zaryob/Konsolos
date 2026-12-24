import QtQuick
import QtQuick.Layouts
import Konsolos.Common

// List entry: optional dot and icon, title, subtitle, tag chip and right text.
Rectangle {
    id: root

    property string kind: "files"
    property string title
    property string subtitle
    property string icon
    property color dotColor: "transparent"
    property string tag
    property string rightText
    property bool selected: false
    property int rowHeight: Theme.rowHeight

    signal clicked()
    signal pressAndHold()

    readonly property color appColor: Theme.appColor(root.kind)
    readonly property color appTint: Theme.appTint(root.kind)

    implicitHeight: rowHeight
    height: rowHeight
    radius: 9
    color: root.selected ? root.appTint : "transparent"
    border.width: 2
    border.color: root.selected ? root.appColor : "transparent"

    RowLayout {
        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
        spacing: 9

        Rectangle {
            visible: root.dotColor.a > 0
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 8
            Layout.preferredHeight: 8
            radius: 4
            color: root.dotColor
        }
        Text {
            visible: root.icon.length > 0
            Layout.alignment: Qt.AlignVCenter
            text: root.icon
            color: root.selected ? root.appColor : Theme.textSoft
            font { family: Theme.mono; pixelSize: 14 }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 1

            Text {
                Layout.fillWidth: true
                visible: root.title.length > 0
                text: root.title
                textFormat: Text.PlainText
                color: Theme.text
                elide: Text.ElideRight
                font { family: Theme.mono; pixelSize: 13; bold: true }
            }
            Text {
                Layout.fillWidth: true
                visible: root.subtitle.length > 0
                text: root.subtitle
                textFormat: Text.PlainText
                color: Theme.muted
                elide: Text.ElideRight
                font { family: Theme.mono; pixelSize: 11 }
            }
        }
        Rectangle {
            visible: root.tag.length > 0
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: tagLabel.implicitWidth + 12
            Layout.preferredHeight: 16
            radius: 5
            color: Theme.chipBg
            Text {
                id: tagLabel
                anchors.centerIn: parent
                text: root.tag
                color: Theme.chipText
                font { family: Theme.mono; pixelSize: 10 }
            }
        }
        Text {
            visible: root.rightText.length > 0
            Layout.alignment: Qt.AlignVCenter
            text: root.rightText
            color: Theme.muted
            font { family: Theme.mono; pixelSize: 11 }
        }
    }

    MouseArea {
        anchors.fill: parent
        pressAndHoldInterval: 600
        onPressAndHold: root.pressAndHold()
        onClicked: root.clicked()
    }
}
