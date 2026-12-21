import QtQuick
import QtQuick.Shapes
import Konsolos.Common

// Sistem simgeleri: her tür kendi tasarım kutusunda çizilir, öğe boyutuna ölçeklenir.
Item {
    id: root

    property string name: ""
    property color color: Theme.retroSoft
    property color fill: "transparent"

    readonly property string kind: {
        switch (name.toLowerCase()) {
        case "nes": return "nes";
        case "snes": case "supernes": case "sfc": return "snes";
        case "gb": case "gameboy": return "gb";
        case "gbc": return "gbc";
        case "gba": return "gba";
        case "md": case "genesis": case "megadrive": return "md";
        case "sms": case "mastersystem": return "sms";
        case "gg": case "gamegear": return "gg";
        case "psx": case "ps1": case "playstation": return "psx";
        case "n64": return "n64";
        case "dreamcast": case "dc": return "dreamcast";
        case "psp": return "psp";
        case "pce": case "pcengine": case "turbografx": return "pce";
        case "ngp": case "neogeopocket": return "ngp";
        case "wswan": case "wonderswan": return "wswan";
        case "vb": case "virtualboy": return "vb";
        case "lynx": return "lynx";
        case "a2600": case "atari2600": return "a2600";
        case "a7800": case "atari7800": return "a7800";
        case "arcade": return "arcade";
        case "pokemini": return "pokemini";
        }
        return "pad";
    }

    readonly property real boxWidth: {
        switch (kind) {
        case "gba": case "psp": case "lynx": return 150;
        case "gg": return 140;
        case "ngp": case "wswan": return 120;
        case "vb": return 110;
        case "snes": case "md": case "sms": case "psx": case "n64": case "dreamcast": case "pad": return 90;
        default: return 80;
        }
    }

    readonly property real boxHeight: {
        switch (kind) {
        case "gba": case "psp": case "lynx": return 90;
        case "gg": return 80;
        case "ngp": case "wswan": case "vb": return 70;
        default: return 60;
        }
    }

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

        Loader {
            anchors.fill: parent
            sourceComponent: root.iconComponent
        }
    }

    readonly property Component iconComponent: {
        switch (kind) {
        case "nes": return compNes;
        case "snes": return compSnes;
        case "gb": return compGb;
        case "gbc": return compGbc;
        case "gba": return compGba;
        case "md": return compMd;
        case "sms": return compSms;
        case "gg": return compGg;
        case "psx": return compPsx;
        case "n64": return compN64;
        case "dreamcast": return compDreamcast;
        case "psp": return compPsp;
        case "pce": return compPce;
        case "ngp": return compNgp;
        case "wswan": return compWswan;
        case "vb": return compVb;
        case "lynx": return compLynx;
        case "a2600": return compA2600;
        case "a7800": return compA7800;
        case "arcade": return compArcade;
        case "pokemini": return compPokemini;
        }
        return compPad;
    }

    // NES: yassı kutu, d-pad, iki yuvarlak ve iki küçük düğme
    Component {
        id: compNes
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 14; startY: 16
                PathLine { x: 66; y: 16 }
                PathArc { x: 70; y: 20; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 70; y: 40 }
                PathArc { x: 66; y: 44; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 14; y: 44 }
                PathArc { x: 10; y: 40; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 10; y: 20 }
                PathArc { x: 14; y: 16; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 17; startY: 30
                PathLine { x: 31; y: 30 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 24; startY: 23
                PathLine { x: 24; y: 37 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 54; centerY: 24; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 62; centerY: 34; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 38; startY: 27
                PathLine { x: 43; y: 27 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 38; startY: 33
                PathLine { x: 43; y: 33 }
            }
        }
    }

    // SNES: kemik biçimli gövde, d-pad, elmas dört düğme
    Component {
        id: compSnes
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 26; startY: 14
                PathLine { x: 64; y: 14 }
                PathArc { x: 76; y: 26; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
                PathLine { x: 76; y: 34 }
                PathArc { x: 64; y: 46; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
                PathLine { x: 26; y: 46 }
                PathArc { x: 14; y: 34; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
                PathLine { x: 14; y: 26 }
                PathArc { x: 26; y: 14; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 22; startY: 30
                PathLine { x: 38; y: 30 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 30; startY: 22
                PathLine { x: 30; y: 38 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 64; centerY: 22; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 72; centerY: 30; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 64; centerY: 38; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 56; centerY: 30; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Game Boy: dikey gövde, ekran, d-pad, çapraz iki düğme
    Component {
        id: compGb
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 27; startY: 4
                PathLine { x: 53; y: 4 }
                PathArc { x: 58; y: 9; radiusX: 5; radiusY: 5; direction: PathArc.Clockwise }
                PathLine { x: 58; y: 47 }
                PathArc { x: 49; y: 56; radiusX: 9; radiusY: 9; direction: PathArc.Clockwise }
                PathLine { x: 27; y: 56 }
                PathArc { x: 22; y: 51; radiusX: 5; radiusY: 5; direction: PathArc.Clockwise }
                PathLine { x: 22; y: 9 }
                PathArc { x: 27; y: 4; radiusX: 5; radiusY: 5; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 30; startY: 11
                PathLine { x: 50; y: 11 }
                PathArc { x: 52; y: 13; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 52; y: 28 }
                PathArc { x: 50; y: 30; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 30; y: 30 }
                PathArc { x: 28; y: 28; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 28; y: 13 }
                PathArc { x: 30; y: 11; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 25; startY: 43
                PathLine { x: 37; y: 43 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 31; startY: 37
                PathLine { x: 31; y: 49 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 46; centerY: 40; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 52; centerY: 46; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Game Boy Color: küçük gövde, ekran, d-pad, iki düğme, hoparlör ızgarası
    Component {
        id: compGbc
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 29; startY: 6
                PathLine { x: 51; y: 6 }
                PathArc { x: 56; y: 11; radiusX: 5; radiusY: 5; direction: PathArc.Clockwise }
                PathLine { x: 56; y: 45 }
                PathArc { x: 47; y: 54; radiusX: 9; radiusY: 9; direction: PathArc.Clockwise }
                PathLine { x: 29; y: 54 }
                PathArc { x: 24; y: 49; radiusX: 5; radiusY: 5; direction: PathArc.Clockwise }
                PathLine { x: 24; y: 11 }
                PathArc { x: 29; y: 6; radiusX: 5; radiusY: 5; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 31; startY: 13
                PathLine { x: 49; y: 13 }
                PathArc { x: 51; y: 15; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 51; y: 29 }
                PathArc { x: 49; y: 31; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 31; y: 31 }
                PathArc { x: 29; y: 29; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 29; y: 15 }
                PathArc { x: 31; y: 13; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 26; startY: 40
                PathLine { x: 38; y: 40 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 32; startY: 34
                PathLine { x: 32; y: 46 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 46; centerY: 37; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 51; centerY: 42; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 42; startY: 50
                PathLine { x: 45; y: 47 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 46; startY: 50
                PathLine { x: 49; y: 47 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 50; startY: 50
                PathLine { x: 53; y: 47 }
            }
        }
    }

    // Game Boy Advance: geniş gövde, ortada ekran, d-pad, iki düğme
    Component {
        id: compGba
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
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
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 53; startY: 24
                PathLine { x: 97; y: 24 }
                PathArc { x: 101; y: 28; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 101; y: 62 }
                PathArc { x: 97; y: 66; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 53; y: 66 }
                PathArc { x: 49; y: 62; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 49; y: 28 }
                PathArc { x: 53; y: 24; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 18; startY: 45
                PathLine { x: 34; y: 45 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 26; startY: 37
                PathLine { x: 26; y: 53 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 122; centerY: 40; radiusX: 5; radiusY: 5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 132; centerY: 52; radiusX: 5; radiusY: 5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Mega Drive: oval gövde, d-pad, yay üzerinde üç düğme
    Component {
        id: compMd
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 15; startY: 32
                PathArc { x: 75; y: 32; radiusX: 30; radiusY: 15; direction: PathArc.Clockwise }
                PathArc { x: 15; y: 32; radiusX: 30; radiusY: 15; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 20; startY: 32
                PathLine { x: 36; y: 32 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 28; startY: 24
                PathLine { x: 28; y: 40 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 55; centerY: 38; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 63; centerY: 33; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 67; centerY: 25; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Master System: kalın dikdörtgen gövde, d-pad, iki düğme
    Component {
        id: compSms
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 17; startY: 18
                PathLine { x: 73; y: 18 }
                PathArc { x: 76; y: 21; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 76; y: 43 }
                PathArc { x: 73; y: 46; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 17; y: 46 }
                PathArc { x: 14; y: 43; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 14; y: 21 }
                PathArc { x: 17; y: 18; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 20; startY: 32
                PathLine { x: 36; y: 32 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 28; startY: 24
                PathLine { x: 28; y: 40 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 60; centerY: 32; radiusX: 4; radiusY: 4; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 69; centerY: 32; radiusX: 4; radiusY: 4; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Game Gear: yatay gövde, ortada ekran, d-pad, iki düğme
    Component {
        id: compGg
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 34; startY: 12
                PathLine { x: 106; y: 12 }
                PathArc { x: 132; y: 38; radiusX: 26; radiusY: 26; direction: PathArc.Clockwise }
                PathLine { x: 132; y: 42 }
                PathArc { x: 106; y: 68; radiusX: 26; radiusY: 26; direction: PathArc.Clockwise }
                PathLine { x: 34; y: 68 }
                PathArc { x: 8; y: 42; radiusX: 26; radiusY: 26; direction: PathArc.Clockwise }
                PathLine { x: 8; y: 38 }
                PathArc { x: 34; y: 12; radiusX: 26; radiusY: 26; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 50; startY: 24
                PathLine { x: 90; y: 24 }
                PathArc { x: 94; y: 28; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 94; y: 52 }
                PathArc { x: 90; y: 56; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 50; y: 56 }
                PathArc { x: 46; y: 52; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 46; y: 28 }
                PathArc { x: 50; y: 24; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 18; startY: 40
                PathLine { x: 34; y: 40 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 26; startY: 32
                PathLine { x: 26; y: 48 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 108; centerY: 34; radiusX: 5; radiusY: 5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 118; centerY: 46; radiusX: 5; radiusY: 5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // PlayStation: iki uzun sap, d-pad, elmas dört yuvarlak düğme
    Component {
        id: compPsx
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 24; startY: 8
                PathLine { x: 66; y: 8 }
                PathArc { x: 72; y: 14; radiusX: 6; radiusY: 6; direction: PathArc.Clockwise }
                PathLine { x: 80; y: 36 }
                PathArc { x: 74; y: 52; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
                PathLine { x: 64; y: 52 }
                PathLine { x: 45; y: 30 }
                PathLine { x: 26; y: 52 }
                PathLine { x: 16; y: 52 }
                PathArc { x: 10; y: 36; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
                PathLine { x: 18; y: 14 }
                PathArc { x: 24; y: 8; radiusX: 6; radiusY: 6; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 24; startY: 28
                PathLine { x: 40; y: 28 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 32; startY: 20
                PathLine { x: 32; y: 36 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 60; centerY: 19; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 67; centerY: 26; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 60; centerY: 33; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 53; centerY: 26; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Nintendo 64: üç kollu gövde, solda d-pad, ortada çubuk, sağda düğmeler
    Component {
        id: compN64
        Shape {
            anchors.fill: parent
            antialiasing: true

            // Üç kollu gövde: geniş üst, sol ve sağ tutamak, ortada uzun kol
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 18; startY: 9
                PathQuad { x: 72; y: 9; controlX: 45; controlY: 2 }
                PathQuad { x: 85; y: 24; controlX: 85; controlY: 11 }
                PathQuad { x: 79; y: 47; controlX: 85; controlY: 40 }
                PathQuad { x: 69; y: 44; controlX: 73; controlY: 52 }
                PathQuad { x: 56; y: 29; controlX: 66; controlY: 31 }
                PathQuad { x: 52; y: 52; controlX: 55; controlY: 45 }
                PathQuad { x: 38; y: 52; controlX: 45; controlY: 59 }
                PathQuad { x: 34; y: 29; controlX: 35; controlY: 45 }
                PathQuad { x: 21; y: 44; controlX: 24; controlY: 31 }
                PathQuad { x: 11; y: 47; controlX: 17; controlY: 52 }
                PathQuad { x: 5; y: 24; controlX: 5; controlY: 40 }
                PathQuad { x: 18; y: 9; controlX: 5; controlY: 11 }
            }
            // d-pad sol kolda
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 11; startY: 22
                PathLine { x: 23; y: 22 }
                PathMove { x: 17; y: 16 }
                PathLine { x: 17; y: 28 }
            }
            // Analog çubuk orta kolda
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 45; centerY: 30; radiusX: 4.5; radiusY: 4.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            // A ve B sağda
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 66; centerY: 24; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 75; centerY: 18; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Dreamcast: yuvarlak üçgen gövde, üstte VMU yuvası, solda çubuk ve d-pad
    Component {
        id: compDreamcast
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 26; startY: 10
                PathLine { x: 64; y: 10 }
                PathArc { x: 74; y: 20; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
                PathLine { x: 64; y: 42 }
                PathArc { x: 26; y: 42; radiusX: 19; radiusY: 19; direction: PathArc.Clockwise }
                PathLine { x: 16; y: 20 }
                PathArc { x: 26; y: 10; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                joinStyle: ShapePath.RoundJoin
                startX: 41; startY: 14
                PathLine { x: 49; y: 14 }
                PathArc { x: 51; y: 16; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 51; y: 22 }
                PathArc { x: 49; y: 24; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 41; y: 24 }
                PathArc { x: 39; y: 22; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 39; y: 16 }
                PathArc { x: 41; y: 14; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 28; centerY: 28; radiusX: 4.5; radiusY: 4.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 26; startY: 38
                PathLine { x: 38; y: 38 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 32; startY: 33
                PathLine { x: 32; y: 43 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 60; centerY: 24; radiusX: 2.5; radiusY: 2.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 66; centerY: 30; radiusX: 2.5; radiusY: 2.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 60; centerY: 36; radiusX: 2.5; radiusY: 2.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 54; centerY: 30; radiusX: 2.5; radiusY: 2.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // PSP: çok geniş gövde, büyük ekran, d-pad, dört düğme ve çubuk
    Component {
        id: compPsp
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 32; startY: 16
                PathLine { x: 118; y: 16 }
                PathArc { x: 144; y: 42; radiusX: 26; radiusY: 26; direction: PathArc.Clockwise }
                PathLine { x: 144; y: 48 }
                PathArc { x: 118; y: 74; radiusX: 26; radiusY: 26; direction: PathArc.Clockwise }
                PathLine { x: 32; y: 74 }
                PathArc { x: 6; y: 48; radiusX: 26; radiusY: 26; direction: PathArc.Clockwise }
                PathLine { x: 6; y: 42 }
                PathArc { x: 32; y: 16; radiusX: 26; radiusY: 26; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 49; startY: 26
                PathLine { x: 101; y: 26 }
                PathArc { x: 104; y: 29; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 104; y: 61 }
                PathArc { x: 101; y: 64; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 49; y: 64 }
                PathArc { x: 46; y: 61; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 46; y: 29 }
                PathArc { x: 49; y: 26; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 18; startY: 40
                PathLine { x: 34; y: 40 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 26; startY: 32
                PathLine { x: 26; y: 48 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 122; centerY: 32; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 130; centerY: 40; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 122; centerY: 48; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 114; centerY: 40; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 26; centerY: 58; radiusX: 4; radiusY: 4; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // PC Engine: kare gövde ve HuCard yuvası
    Component {
        id: compPce
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 22; startY: 16
                PathLine { x: 58; y: 16 }
                PathArc { x: 62; y: 20; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 62; y: 50 }
                PathArc { x: 58; y: 54; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 22; y: 54 }
                PathArc { x: 18; y: 50; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 18; y: 20 }
                PathArc { x: 22; y: 16; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                joinStyle: ShapePath.RoundJoin
                startX: 31; startY: 25
                PathLine { x: 49; y: 25 }
                PathArc { x: 52; y: 28; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 52; y: 30 }
                PathArc { x: 49; y: 33; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 31; y: 33 }
                PathArc { x: 28; y: 30; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 28; y: 28 }
                PathArc { x: 31; y: 25; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 55; centerY: 47; radiusX: 2.5; radiusY: 2.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Neo Geo Pocket: yatay gövde, solda çubuk, ekran ve iki düğme
    Component {
        id: compNgp
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 28; startY: 16
                PathLine { x: 92; y: 16 }
                PathArc { x: 110; y: 34; radiusX: 18; radiusY: 18; direction: PathArc.Clockwise }
                PathLine { x: 110; y: 36 }
                PathArc { x: 92; y: 54; radiusX: 18; radiusY: 18; direction: PathArc.Clockwise }
                PathLine { x: 28; y: 54 }
                PathArc { x: 10; y: 36; radiusX: 18; radiusY: 18; direction: PathArc.Clockwise }
                PathLine { x: 10; y: 34 }
                PathArc { x: 28; y: 16; radiusX: 18; radiusY: 18; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 33; startY: 24
                PathLine { x: 63; y: 24 }
                PathArc { x: 66; y: 27; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 66; y: 43 }
                PathArc { x: 63; y: 46; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 33; y: 46 }
                PathArc { x: 30; y: 43; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 30; y: 27 }
                PathArc { x: 33; y: 24; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 21; centerY: 35; radiusX: 5; radiusY: 5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 86; centerY: 30; radiusX: 4.5; radiusY: 4.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 96; centerY: 40; radiusX: 4.5; radiusY: 4.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // WonderSwan: yatay gövde, iki küçük d-pad, ekran ve iki düğme
    Component {
        id: compWswan
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 24; startY: 18
                PathLine { x: 96; y: 18 }
                PathArc { x: 108; y: 30; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
                PathLine { x: 108; y: 42 }
                PathArc { x: 96; y: 54; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
                PathLine { x: 24; y: 54 }
                PathArc { x: 12; y: 42; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
                PathLine { x: 12; y: 30 }
                PathArc { x: 24; y: 18; radiusX: 12; radiusY: 12; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 49; startY: 24
                PathLine { x: 73; y: 24 }
                PathArc { x: 76; y: 27; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 76; y: 45 }
                PathArc { x: 73; y: 48; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 49; y: 48 }
                PathArc { x: 46; y: 45; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 46; y: 27 }
                PathArc { x: 49; y: 24; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 21; startY: 40
                PathLine { x: 31; y: 40 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 26; startY: 35
                PathLine { x: 26; y: 45 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 28; startY: 26
                PathLine { x: 38; y: 26 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 33; startY: 21
                PathLine { x: 33; y: 31 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 88; centerY: 32; radiusX: 4; radiusY: 4; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 96; centerY: 42; radiusX: 4; radiusY: 4; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Virtual Boy: geniş vizör ve küçük ayak
    Component {
        id: compVb
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 20; startY: 14
                PathLine { x: 90; y: 14 }
                PathArc { x: 100; y: 24; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
                PathLine { x: 100; y: 34 }
                PathArc { x: 90; y: 44; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
                PathLine { x: 20; y: 44 }
                PathArc { x: 10; y: 34; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
                PathLine { x: 10; y: 24 }
                PathArc { x: 20; y: 14; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 36; centerY: 29; radiusX: 8; radiusY: 8; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 74; centerY: 29; radiusX: 8; radiusY: 8; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 50; startY: 44
                PathLine { x: 44; y: 56 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 60; startY: 44
                PathLine { x: 66; y: 56 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 38; startY: 60
                PathLine { x: 72; y: 60 }
            }
        }
    }

    // Atari Lynx: çok geniş gövde, iki tutamak, ekran, d-pad, iki düğme
    Component {
        id: compLynx
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 28; startY: 18
                PathLine { x: 122; y: 18 }
                PathArc { x: 142; y: 38; radiusX: 20; radiusY: 20; direction: PathArc.Clockwise }
                PathLine { x: 142; y: 56 }
                PathArc { x: 126; y: 72; radiusX: 16; radiusY: 16; direction: PathArc.Clockwise }
                PathLine { x: 104; y: 72 }
                PathCubic {
                    control1X: 96; control1Y: 64
                    control2X: 86; control2Y: 60
                    x: 75; y: 60
                }
                PathCubic {
                    control1X: 64; control1Y: 60
                    control2X: 54; control2Y: 64
                    x: 46; y: 72
                }
                PathLine { x: 24; y: 72 }
                PathArc { x: 8; y: 56; radiusX: 16; radiusY: 16; direction: PathArc.Clockwise }
                PathLine { x: 8; y: 38 }
                PathArc { x: 28; y: 18; radiusX: 20; radiusY: 20; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 57; startY: 26
                PathLine { x: 93; y: 26 }
                PathArc { x: 96; y: 29; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 96; y: 53 }
                PathArc { x: 93; y: 56; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 57; y: 56 }
                PathArc { x: 54; y: 53; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
                PathLine { x: 54; y: 29 }
                PathArc { x: 57; y: 26; radiusX: 3; radiusY: 3; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 18; startY: 45
                PathLine { x: 34; y: 45 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 26; startY: 37
                PathLine { x: 26; y: 53 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 118; centerY: 36; radiusX: 5; radiusY: 5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 127; centerY: 48; radiusX: 5; radiusY: 5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Atari 2600: kare taban, topuzlu çubuk, sol üstte yuvarlak düğme
    Component {
        id: compA2600
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 20; startY: 28
                PathLine { x: 60; y: 28 }
                PathArc { x: 64; y: 32; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 64; y: 50 }
                PathArc { x: 60; y: 54; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 20; y: 54 }
                PathArc { x: 16; y: 50; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 16; y: 32 }
                PathArc { x: 20; y: 28; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 40; startY: 28
                PathLine { x: 40; y: 18 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc { centerX: 40; centerY: 13; radiusX: 5; radiusY: 5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 24; centerY: 38; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Atari 7800: yuvarlak taban, uzun çubuk, iki yan düğme
    Component {
        id: compA7800
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 26; startY: 32
                PathLine { x: 54; y: 32 }
                PathArc { x: 64; y: 42; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
                PathLine { x: 64; y: 46 }
                PathArc { x: 54; y: 56; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
                PathLine { x: 26; y: 56 }
                PathArc { x: 16; y: 46; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
                PathLine { x: 16; y: 42 }
                PathArc { x: 26; y: 32; radiusX: 10; radiusY: 10; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                capStyle: ShapePath.RoundCap
                startX: 40; startY: 32
                PathLine { x: 40; y: 16 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                PathAngleArc { centerX: 40; centerY: 11; radiusX: 5; radiusY: 5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 28; centerY: 42; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 52; centerY: 42; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Arcade: kabin ön yüzü, marquee, ekran, kumanda paneli
    Component {
        id: compArcade
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 26; startY: 8
                PathLine { x: 54; y: 8 }
                PathArc { x: 58; y: 12; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 64; y: 52 }
                PathArc { x: 60; y: 56; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 20; y: 56 }
                PathArc { x: 16; y: 52; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
                PathLine { x: 22; y: 12 }
                PathArc { x: 26; y: 8; radiusX: 4; radiusY: 4; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                joinStyle: ShapePath.RoundJoin
                startX: 28; startY: 15
                PathLine { x: 52; y: 15 }
                PathArc { x: 54; y: 17; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 54; y: 19 }
                PathArc { x: 52; y: 21; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 28; y: 21 }
                PathArc { x: 26; y: 19; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 26; y: 17 }
                PathArc { x: 28; y: 15; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 27; startY: 26
                PathLine { x: 53; y: 26 }
                PathArc { x: 55; y: 28; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 55; y: 40 }
                PathArc { x: 53; y: 42; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 27; y: 42 }
                PathArc { x: 25; y: 40; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 25; y: 28 }
                PathArc { x: 27; y: 26; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                capStyle: ShapePath.RoundCap
                startX: 19; startY: 46
                PathLine { x: 61; y: 46 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2
                capStyle: ShapePath.RoundCap
                startX: 30; startY: 52
                PathLine { x: 30; y: 55 }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2
                PathAngleArc { centerX: 30; centerY: 50; radiusX: 2.5; radiusY: 2.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2
                PathAngleArc { centerX: 46; centerY: 51; radiusX: 2.5; radiusY: 2.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2
                PathAngleArc { centerX: 54; centerY: 51; radiusX: 2.5; radiusY: 2.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Pokemon Mini: küçük yumurta gövde, ekran ve tek düğme
    Component {
        id: compPokemini
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 40; startY: 6
                PathCubic {
                    control1X: 50; control1Y: 6
                    control2X: 56; control2Y: 16
                    x: 56; y: 30
                }
                PathCubic {
                    control1X: 56; control1Y: 46
                    control2X: 52; control2Y: 54
                    x: 40; y: 54
                }
                PathCubic {
                    control1X: 28; control1Y: 54
                    control2X: 24; control2Y: 46
                    x: 24; y: 30
                }
                PathCubic {
                    control1X: 24; control1Y: 16
                    control2X: 30; control2Y: 6
                    x: 40; y: 6
                }
            }
            ShapePath {
                fillColor: root.fill
                strokeColor: root.color
                strokeWidth: 3
                joinStyle: ShapePath.RoundJoin
                startX: 33; startY: 20
                PathLine { x: 47; y: 20 }
                PathArc { x: 49; y: 22; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 49; y: 34 }
                PathArc { x: 47; y: 36; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 33; y: 36 }
                PathArc { x: 31; y: 34; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
                PathLine { x: 31; y: 22 }
                PathArc { x: 33; y: 20; radiusX: 2; radiusY: 2; direction: PathArc.Clockwise }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 40; centerY: 44; radiusX: 3.5; radiusY: 3.5; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }

    // Genel kumanda: d-pad ve dört düğme
    Component {
        id: compPad
        Shape {
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 3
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
                strokeWidth: 2.5
                PathAngleArc { centerX: 58; centerY: 24; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 68; centerY: 24; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 58; centerY: 36; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.color
                strokeWidth: 2.5
                PathAngleArc { centerX: 68; centerY: 36; radiusX: 3; radiusY: 3; startAngle: 0; sweepAngle: 360; moveToStart: true }
            }
        }
    }
}
