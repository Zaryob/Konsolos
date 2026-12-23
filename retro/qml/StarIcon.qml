import QtQuick
import QtQuick.Shapes
import Konsolos.Common

// Star icon: filled or outlined, scaled from the design's 24x24 grid.
Item {
    id: star

    property color color: Theme.retroStar
    property bool outline: false
    property real size: 14

    implicitWidth: size
    implicitHeight: size
    width: size
    height: size

    Item {
        width: 24
        height: 24
        transform: Scale {
            origin.x: 0
            origin.y: 0
            xScale: star.size / 24
            yScale: star.size / 24
        }

        Shape {
            anchors.fill: parent
            antialiasing: true
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                fillColor: star.outline ? "transparent" : star.color
                strokeColor: star.color
                strokeWidth: star.outline ? 2 : 0
                joinStyle: ShapePath.RoundJoin
                startX: 12
                startY: 2
                PathLine { x: 15; y: 9 }
                PathLine { x: 22; y: 9.5 }
                PathLine { x: 17; y: 14.5 }
                PathLine { x: 18.5; y: 22 }
                PathLine { x: 12; y: 18 }
                PathLine { x: 5.5; y: 22 }
                PathLine { x: 7; y: 14.5 }
                PathLine { x: 2; y: 9.5 }
                PathLine { x: 9; y: 9 }
                PathLine { x: 12; y: 2 }
            }
        }
    }
}
