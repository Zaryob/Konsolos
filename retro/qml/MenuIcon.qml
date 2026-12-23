import QtQuick
import QtQuick.Shapes
import Konsolos.Common

// Menu icons: the design's 24x24 grid scaled to 16x16.
Item {
    id: icon

    property string name: ""
    property color color: Theme.retroSoft

    implicitWidth: 16
    implicitHeight: 16
    width: implicitWidth
    height: implicitHeight

    Item {
        id: canvas
        width: 24
        height: 24
        transform: Scale { xScale: 16 / 24; yScale: 16 / 24 }

        // play
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: icon.name === "play"
            // The default renderer leaves filled shapes empty.
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: icon.color
                strokeColor: "transparent"
                strokeWidth: 0
                startX: 6
                startY: 4
                PathLine { x: 20; y: 12 }
                PathLine { x: 6; y: 20 }
                PathLine { x: 6; y: 4 }
            }
        }

        // save
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: icon.name === "save"
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                joinStyle: ShapePath.MiterJoin
                startX: 5
                startY: 3
                PathLine { x: 16; y: 3 }
                PathLine { x: 19; y: 6 }
                PathLine { x: 19; y: 21 }
                PathLine { x: 5; y: 21 }
                PathLine { x: 5; y: 3 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 8
                startY: 3
                PathLine { x: 15; y: 3 }
                PathLine { x: 15; y: 8 }
                PathLine { x: 8; y: 8 }
                PathLine { x: 8; y: 3 }
            }
        }

        // load
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: icon.name === "load"
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                capStyle: ShapePath.RoundCap
                startX: 3
                startY: 12
                PathLine { x: 3; y: 4 }
                PathLine { x: 11; y: 4 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                capStyle: ShapePath.RoundCap
                startX: 3
                startY: 4
                PathLine { x: 10; y: 11 }
                PathArc {
                    x: 12
                    y: 6
                    radiusX: 7
                    radiusY: 7
                    useLargeArc: true
                    direction: PathArc.Counterclockwise
                }
            }
        }

        // ff
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: icon.name === "ff"
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                joinStyle: ShapePath.RoundJoin
                startX: 3
                startY: 5
                PathLine { x: 11; y: 12 }
                PathLine { x: 3; y: 19 }
                PathLine { x: 3; y: 5 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                joinStyle: ShapePath.RoundJoin
                startX: 12
                startY: 5
                PathLine { x: 20; y: 12 }
                PathLine { x: 12; y: 19 }
                PathLine { x: 12; y: 5 }
            }
        }

        // volume
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: icon.name === "volume"
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: icon.color
                strokeColor: "transparent"
                strokeWidth: 0
                startX: 3
                startY: 9
                PathLine { x: 7; y: 9 }
                PathLine { x: 12; y: 4 }
                PathLine { x: 12; y: 20 }
                PathLine { x: 7; y: 15 }
                PathLine { x: 3; y: 15 }
                PathLine { x: 3; y: 9 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                PathAngleArc { centerX: 12; centerY: 12; radiusX: 4; radiusY: 4; startAngle: -50; sweepAngle: 100 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                PathAngleArc { centerX: 12; centerY: 12; radiusX: 8.5; radiusY: 8.5; startAngle: -50; sweepAngle: 100 }
            }
        }

        // camera
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: icon.name === "camera"
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 5
                startY: 7
                PathLine { x: 19; y: 7 }
                PathLine { x: 21; y: 9 }
                PathLine { x: 21; y: 18 }
                PathLine { x: 19; y: 20 }
                PathLine { x: 5; y: 20 }
                PathLine { x: 3; y: 18 }
                PathLine { x: 3; y: 9 }
                PathLine { x: 5; y: 7 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                PathAngleArc {
                    centerX: 12
                    centerY: 13.5
                    radiusX: 3.5
                    radiusY: 3.5
                    startAngle: 0
                    sweepAngle: 360
                    moveToStart: true
                }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 8
                startY: 7
                PathLine { x: 10; y: 4 }
                PathLine { x: 14; y: 4 }
                PathLine { x: 16; y: 7 }
            }
        }

        // gear
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: icon.name === "gear"
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                PathAngleArc {
                    centerX: 12
                    centerY: 12
                    radiusX: 3
                    radiusY: 3
                    startAngle: 0
                    sweepAngle: 360
                    moveToStart: true
                }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 12
                startY: 2
                PathLine { x: 12; y: 5 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 12
                startY: 19
                PathLine { x: 12; y: 22 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 2
                startY: 12
                PathLine { x: 5; y: 12 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 19
                startY: 12
                PathLine { x: 22; y: 12 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 4.9
                startY: 4.9
                PathLine { x: 7; y: 7 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 17
                startY: 17
                PathLine { x: 19.1; y: 19.1 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 4.9
                startY: 19.1
                PathLine { x: 7; y: 17 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                startX: 17
                startY: 7
                PathLine { x: 19.1; y: 4.9 }
            }
        }

        // exit
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: icon.name === "exit"
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                capStyle: ShapePath.RoundCap
                startX: 9
                startY: 4
                PathLine { x: 5; y: 4 }
                PathLine { x: 5; y: 20 }
                PathLine { x: 9; y: 20 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                capStyle: ShapePath.RoundCap
                startX: 15
                startY: 8
                PathLine { x: 19; y: 12 }
                PathLine { x: 15; y: 16 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: icon.color
                strokeWidth: 2
                capStyle: ShapePath.RoundCap
                startX: 19
                startY: 12
                PathLine { x: 9; y: 12 }
            }
        }
    }
}
