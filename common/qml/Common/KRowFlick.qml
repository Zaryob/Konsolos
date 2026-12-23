import QtQuick

// A scrolling column of rows made by a Repeater. The current row is always kept in view, also
// when rows are added, removed or grow. A ListView does this by itself; use this one when the
// rows have different heights or there is something above them.
Flickable {
    id: root

    required property Column column
    required property Repeater rows
    property int current: 0        // -1: what is above the rows
    property int tail: 8           // space below the last row

    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: width
    contentHeight: column.implicitHeight + tail

    function showCurrent() {
        root.column.forceLayout()      // the rows may have just been created
        const end = Math.max(0, root.contentHeight - root.height)
        if (root.current <= 0) {
            // The first row takes what is above it along, if both fit.
            const first = root.rows.itemAt(0)
            if (root.current < 0 || !first || first.y + first.height <= root.height) {
                root.contentY = 0
                return
            }
        }
        const row = root.rows.itemAt(root.current)
        if (!row || root.height <= 0 || root.moving)
            return
        const margin = 4
        if (row.y - margin < root.contentY || row.height + 2 * margin > root.height)
            root.contentY = Math.max(0, Math.min(end, row.y - margin))
        else if (row.y + row.height + margin > root.contentY + root.height)
            root.contentY = Math.min(end, row.y + row.height + margin - root.height)
    }

    onCurrentChanged: Qt.callLater(root.showCurrent)
    onContentHeightChanged: Qt.callLater(root.showCurrent)
    onHeightChanged: Qt.callLater(root.showCurrent)
}
