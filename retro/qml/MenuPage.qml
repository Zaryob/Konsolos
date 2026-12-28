import QtQuick
import Konsolos.Common
import KonsolosRetro

// A page of the pause menu: title, a line of news, a list of rows and what the keys do.
Rectangle {
    id: page

    property string title: ""
    property string message: ""
    property string hint: ""
    property var entries: []
    property int currentRow: 0
    property int rowHeight: 36

    signal activated(int index)

    color: Theme.retroPanel

    // The list may have been replaced; the row stays where it was, and in sight.
    function show(rows) {
        const kept = currentRow;
        entries = rows;
        currentRow = Math.max(0, Math.min(kept, rows.length - 1));
        list.positionViewAtIndex(currentRow, ListView.Contain);
    }

    function move(delta) {
        if (entries.length === 0)
            return;
        currentRow = (currentRow + delta + entries.length) % entries.length;
        list.positionViewAtIndex(currentRow, ListView.Contain);
    }

    // Taps do not reach the menu underneath.
    TapHandler {}

    Text {
        id: titleText
        x: 24
        y: 14
        text: page.title
        color: Theme.retroText
        font {
            family: Theme.display
            pixelSize: 19
            bold: true
        }
    }
    Text {
        objectName: "pageMessage"
        anchors {
            left: titleText.right
            leftMargin: 16
            right: parent.right
            rightMargin: 24
            baseline: titleText.baseline
        }
        horizontalAlignment: Text.AlignRight
        text: page.message
        color: Theme.retroAccent
        elide: Text.ElideRight
        font {
            family: Theme.sans
            pixelSize: 13
        }
    }

    ListView {
        id: list
        anchors {
            top: titleText.bottom
            topMargin: 10
            left: parent.left
            leftMargin: 12
            right: parent.right
            rightMargin: 12
            bottom: hintText.top
            bottomMargin: 8
        }
        clip: true
        spacing: 2
        model: page.entries

        delegate: MenuRow {
            required property int index
            required property var modelData

            width: list.width
            height: page.rowHeight
            action: modelData.act
            label: modelData.label
            icon: ""
            current: page.currentRow === index
            rightText: modelData.value
            onActivated: page.activated(index)
        }
    }

    Text {
        id: hintText
        anchors {
            left: parent.left
            leftMargin: 24
            right: parent.right
            rightMargin: 24
            bottom: parent.bottom
            bottomMargin: 14
        }
        text: page.hint
        color: Theme.retroQuiet
        elide: Text.ElideRight
        font {
            family: Theme.sans
            pixelSize: 12
        }
    }
}
