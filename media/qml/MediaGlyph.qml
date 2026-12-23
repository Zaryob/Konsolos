import QtQuick
import Konsolos.Common
import QtQuick.Shapes

// Transport glyphs drawn as shapes (no font dependency): prev, next, play,
// pause, stop. 24x24 design box.
Item {
    id: root
    property string name: "play"
    property color color: Theme.text
    property real size: 18

    readonly property var paths: ({
        "play":  "M7 4 L20 12 L7 20 Z",
        "pause": "M6 4 H10 V20 H6 Z M14 4 H18 V20 H14 Z",
        "stop":  "M5 5 H19 V19 H5 Z",
        "prev":  "M5 4 H8 V20 H5 Z M20 4 L9 12 L20 20 Z",
        "next":  "M16 4 H19 V20 H16 Z M4 4 L15 12 L4 20 Z"
    })

    width: size
    height: size

    Shape {
        width: 24
        height: 24
        anchors.centerIn: parent
        scale: root.size / 24
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: root.color
            strokeColor: "transparent"
            PathSvg { path: root.paths[root.name] || "" }
        }
    }
}
