import QtQuick
import QtQuick.Shapes
import Konsolos.Common

// Sistem simgeleri: tasarım SVG koordinatları öğe boyutuna ölçeklenir.
Item {
    id: root

    property string name: ""
    property color color: Theme.retroSoft
    property color fill: "transparent"

    readonly property string kind: {
        if (name === "gb" || name === "gbc")
            return "gb";
        if (name === "gba")
            return "gba";
        if (name === "md" || name === "genesis" || name === "megadrive")
            return "md";
        return "pad";
    }
    readonly property real boxWidth: kind === "gba" ? 150 : kind === "gb" ? 80 : 90
    readonly property real boxHeight: kind === "gba" ? 90 : 60
    readonly property real factor: width > 0 && height > 0
        ? Math.min(width / boxWidth, height / boxHeight) : 1

    implicitWidth: boxWidth
    implicitHeight: boxHeight

    Item {
        id: canvas
        width: root.boxWidth
        height: root.boxHeight
        anchors.centerIn: parent
        transform: Scale {
            origin.x: root.boxWidth / 2
            origin.y: root.boxHeight / 2
            xScale: root.factor
            yScale: root.factor
        }

        // Game Boy: gövde, ekran, d-pad, tek düğme
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: root.kind === "gb"

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 22; startY: 4
                PathLine { x: 58; y: 4 }
                PathArc { x: 64; y: 10; radiusX: 6; radiusY: 6; direction: PathArc.Clockwise }
                PathLine { x: 64; y: 50 }
                PathArc { x: 58; y: 56; radiusX: 6; radiusY: 6; direction: PathArc.Clockwise }
                PathLine { x: 22; y: 56 }
                PathArc { x: 16; y: 50; radiusX: 6; radiusY: 6; direction: PathArc.Clockwise }
                PathLine { x: 16; y: 10 }
                PathArc { x: 22; y: 4; radiusX: 6; radiusY: 6; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                startX: 26; startY: 11
                PathLine { x: 54; y: 11 }
                PathArc { x: 56; y: 13; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 56; y: 33 }
                PathArc { x: 54; y: 35; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 26; y: 35 }
                PathArc { x: 24; y: 33; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 24; y: 13 }
                PathArc { x: 26; y: 11; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 26; startY: 45
                PathLine { x: 34; y: 45 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 30; startY: 41
                PathLine { x: 30; y: 49 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc {
                    centerX: 50; centerY: 45
                    radiusX: 3; radiusY: 3
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
        }

        // Game Boy Advance: geniş gövde, ekran, d-pad, iki düğme
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: root.kind === "gba"

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 4
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                startX: 34; startY: 10
                PathLine { x: 116; y: 10 }
                PathArc { x: 146; y: 40; radiusX: 30; radiusY: 30; direction: PathArc.Clockwise }
                PathLine { x: 146; y: 50 }
                PathArc { x: 116; y: 80; radiusX: 30; radiusY: 30; direction: PathArc.Clockwise }
                PathLine { x: 34; y: 80 }
                PathArc { x: 4; y: 50; radiusX: 30; radiusY: 30; direction: PathArc.Clockwise }
                PathLine { x: 4; y: 40 }
                PathArc { x: 34; y: 10; radiusX: 30; radiusY: 30; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 4
                startX: 49; startY: 20
                PathLine { x: 101; y: 20 }
                PathArc { x: 105; y: 24; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 105; y: 60 }
                PathArc { x: 101; y: 64; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 49; y: 64 }
                PathArc { x: 45; y: 60; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 45; y: 24 }
                PathArc { x: 49; y: 20; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 4
                capStyle: ShapePath.RoundCap
                startX: 18; startY: 45
                PathLine { x: 34; y: 45 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 4
                capStyle: ShapePath.RoundCap
                startX: 26; startY: 37
                PathLine { x: 26; y: 53 }
            }
            ShapePath {
                fillColor: root.color
                strokeColor: "transparent"
                strokeWidth: 0
                PathAngleArc {
                    centerX: 122; centerY: 40
                    radiusX: 5; radiusY: 5
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
            ShapePath {
                fillColor: root.color
                strokeColor: "transparent"
                strokeWidth: 0
                PathAngleArc {
                    centerX: 132; centerY: 52
                    radiusX: 5; radiusY: 5
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
        }

        // Mega Drive: kumanda, d-pad, üç düğme
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: root.kind === "md"

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                startX: 21; startY: 14
                PathLine { x: 69; y: 14 }
                PathArc { x: 69; y: 48; radiusX: 17; radiusY: 17; direction: PathArc.Clockwise }
                PathLine { x: 21; y: 48 }
                PathArc { x: 21; y: 14; radiusX: 17; radiusY: 17; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 16; startY: 31
                PathLine { x: 28; y: 31 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 22; startY: 25
                PathLine { x: 22; y: 37 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc {
                    centerX: 62; centerY: 31
                    radiusX: 3; radiusY: 3
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc {
                    centerX: 70; centerY: 26
                    radiusX: 3; radiusY: 3
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc {
                    centerX: 72; centerY: 36
                    radiusX: 3; radiusY: 3
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
        }

        // Genel kumanda: d-pad ve dört düğme
        Shape {
            anchors.fill: parent
            antialiasing: true
            visible: root.kind === "pad"

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                startX: 24; startY: 12
                PathLine { x: 66; y: 12 }
                PathArc { x: 66; y: 48; radiusX: 18; radiusY: 18; direction: PathArc.Clockwise }
                PathLine { x: 24; y: 48 }
                PathArc { x: 24; y: 12; radiusX: 18; radiusY: 18; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 15; startY: 30
                PathLine { x: 27; y: 30 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 21; startY: 24
                PathLine { x: 21; y: 36 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc {
                    centerX: 58; centerY: 24
                    radiusX: 3; radiusY: 3
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc {
                    centerX: 68; centerY: 24
                    radiusX: 3; radiusY: 3
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc {
                    centerX: 58; centerY: 36
                    radiusX: 3; radiusY: 3
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc {
                    centerX: 68; centerY: 36
                    radiusX: 3; radiusY: 3
                    startAngle: 0; sweepAngle: 360
                    moveToStart: true
                }
            }
        }
    }
}
