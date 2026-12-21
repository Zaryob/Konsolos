import QtQuick
import QtQuick.Shapes
import Konsolos.Common

// Console icons: each system is drawn in a 96x64 design box with three
// paths (body, fine detail, filled parts) and scaled to the item's size.
// Shapes only; no text or brand marks.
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
        case "3do": case "panasonic3do": return "3do";
        }
        return "pad";
    }

    // [body, detail, fill] SVG paths
    readonly property var art: ({
        "nes": [
            "M7 15H89A3 3 0 0 1 92 18V46A3 3 0 0 1 89 49H7A3 3 0 0 1 4 46V18A3 3 0 0 1 7 15ZM13 32H27M20 25V39",
            "M38 37h6M50 37h6M35 22H59A2 2 0 0 1 61 24V28A2 2 0 0 1 59 30H35A2 2 0 0 1 33 28V24A2 2 0 0 1 35 22Z",
            "M65 36A5 5 0 1 0 75 36A5 5 0 1 0 65 36ZM78 36A5 5 0 1 0 88 36A5 5 0 1 0 78 36Z"],
        "snes": [
            "M24 14Q48 19 72 14A18 18 0 0 1 72 50Q48 45 24 50A18 18 0 0 1 24 14ZM17 32H31M24 25V39",
            "M41 35l5 -3M50 35l5 -3",
            "M68.5 24A3.5 3.5 0 1 0 75.5 24A3.5 3.5 0 1 0 68.5 24ZM76.5 32A3.5 3.5 0 1 0 83.5 32A3.5 3.5 0 1 0 76.5 32ZM68.5 40A3.5 3.5 0 1 0 75.5 40A3.5 3.5 0 1 0 68.5 40ZM60.5 32A3.5 3.5 0 1 0 67.5 32A3.5 3.5 0 1 0 60.5 32Z"],
        "gb": [
            "M32 3H64Q68 3 68 7V46Q68 61 53 61H32Q28 61 28 57V7Q28 3 32 3ZM32.5 42H41.5M37 37.5V46.5",
            "M34.5 8H61.5A2 2 0 0 1 63.5 10V29A2 2 0 0 1 61.5 31H34.5A2 2 0 0 1 32.5 29V10A2 2 0 0 1 34.5 8ZM39 54l4 -2M46 54l4 -2M58 57l5 -5M62 55l3 -3M52.2 45A2.8 2.8 0 1 0 57.8 45A2.8 2.8 0 1 0 52.2 45ZM58.7 40A2.8 2.8 0 1 0 64.3 40A2.8 2.8 0 1 0 58.7 40Z",
            "M39 12H57A1 1 0 0 1 58 13V26A1 1 0 0 1 57 27H39A1 1 0 0 1 38 26V13A1 1 0 0 1 39 12Z"],
        "gbc": [
            "M34 4H62Q66 4 66 8V48Q66 60 48 61Q30 60 30 48V8Q30 4 34 4ZM34.5 41H43.5M39 36.5V45.5",
            "M37.5 9H58.5A4 4 0 0 1 62.5 13V26A4 4 0 0 1 58.5 30H37.5A4 4 0 0 1 33.5 26V13A4 4 0 0 1 37.5 9ZM42 52l3 -1.5M48 52l3 -1.5M51.7 44A2.8 2.8 0 1 0 57.3 44A2.8 2.8 0 1 0 51.7 44ZM57.7 39.5A2.8 2.8 0 1 0 63.3 39.5A2.8 2.8 0 1 0 57.7 39.5Z",
            "M39 12.5H57A1 1 0 0 1 58 13.5V25.5A1 1 0 0 1 57 26.5H39A1 1 0 0 1 38 25.5V13.5A1 1 0 0 1 39 12.5Z"],
        "gba": [
            "M24 16H72Q92 16 92 35Q92 54 72 54H24Q4 54 4 35Q4 16 24 16ZM13.5 34H24.5M19 28.5V39.5",
            "M9 20Q13 10 25 10M87 20Q83 10 71 10M69.5 38A3.5 3.5 0 1 0 76.5 38A3.5 3.5 0 1 0 69.5 38ZM77.5 31A3.5 3.5 0 1 0 84.5 31A3.5 3.5 0 1 0 77.5 31Z",
            "M35.5 25H60.5A1.5 1.5 0 0 1 62 26.5V42.5A1.5 1.5 0 0 1 60.5 44H35.5A1.5 1.5 0 0 1 34 42.5V26.5A1.5 1.5 0 0 1 35.5 25Z"],
        "md": [
            "M10 20Q26 10 48 18Q70 10 86 20Q95 31 88 45Q80 57 66 52Q48 46 30 52Q16 57 8 45Q1 31 10 20ZM16 34A9 9 0 1 0 34 34A9 9 0 1 0 16 34ZM20.5 34H29.5M25 29.5V38.5",
            "M44 30h8",
            "M56 41A4 4 0 1 0 64 41A4 4 0 1 0 56 41ZM66 36A4 4 0 1 0 74 36A4 4 0 1 0 66 36ZM76 31A4 4 0 1 0 84 31A4 4 0 1 0 76 31Z"],
        "sms": [
            "M11 14H85A5 5 0 0 1 90 19V45A5 5 0 0 1 85 50H11A5 5 0 0 1 6 45V19A5 5 0 0 1 11 14ZM19 32H29M24 27V37",
            "M18 22H30A4 4 0 0 1 34 26V38A4 4 0 0 1 30 42H18A4 4 0 0 1 14 38V26A4 4 0 0 1 18 22Z",
            "M56.5 35A5.5 5.5 0 1 0 67.5 35A5.5 5.5 0 1 0 56.5 35ZM71.5 35A5.5 5.5 0 1 0 82.5 35A5.5 5.5 0 1 0 71.5 35Z"],
        "gg": [
            "M15 10H81A12 12 0 0 1 93 22V42A12 12 0 0 1 81 54H15A12 12 0 0 1 3 42V22A12 12 0 0 1 15 10ZM10.5 33H21.5M16 27.5V38.5",
            "M33 14H63A4 4 0 0 1 67 18V46A4 4 0 0 1 63 50H33A4 4 0 0 1 29 46V18A4 4 0 0 1 33 14ZM72.7 37A3.3 3.3 0 1 0 79.3 37A3.3 3.3 0 1 0 72.7 37ZM80.7 30A3.3 3.3 0 1 0 87.3 30A3.3 3.3 0 1 0 80.7 30Z",
            "M35 19H61A1 1 0 0 1 62 20V40A1 1 0 0 1 61 41H35A1 1 0 0 1 34 40V20A1 1 0 0 1 35 19Z"],
        "psx": [
            "M22 10H74Q86 10 88 21L94 48Q96 58 86 58Q80 58 76 50L71 41H25L20 50Q16 58 10 58Q0 58 2 48L8 21Q10 10 22 10ZM17 26H29M23 20V32",
            "M41 25h4M51 25h4",
            "M70 19A3 3 0 1 0 76 19A3 3 0 1 0 70 19ZM77 26A3 3 0 1 0 83 26A3 3 0 1 0 77 26ZM70 33A3 3 0 1 0 76 33A3 3 0 1 0 70 33ZM63 26A3 3 0 1 0 69 26A3 3 0 1 0 63 26Z"],
        "n64": [
            "M21 11Q48 4 75 11Q88 13 88 26Q88 42 82 49Q76 54 72 46Q69 33 59 31Q58 47 55 54Q48 61 41 54Q38 47 37 31Q27 33 24 46Q20 54 14 49Q8 42 8 26Q8 13 21 11ZM14.5 24H25.5M20 18.5V29.5",
            "M65.7 26A3.3 3.3 0 1 0 72.3 26A3.3 3.3 0 1 0 65.7 26ZM74.7 20A3.3 3.3 0 1 0 81.3 20A3.3 3.3 0 1 0 74.7 20Z",
            "M43.5 32A4.5 4.5 0 1 0 52.5 32A4.5 4.5 0 1 0 43.5 32Z"],
        "dreamcast": [
            "M14 6H82Q93 6 91 18L85 44Q82 58 70 58Q62 58 58 50H38Q34 58 26 58Q14 58 11 44L5 18Q3 6 14 6ZM17 20A5 5 0 1 0 27 20A5 5 0 1 0 17 20ZM22 39H32M27 34V44",
            "M39.5 9H56.5A2.5 2.5 0 0 1 59 11.5V23.5A2.5 2.5 0 0 1 56.5 26H39.5A2.5 2.5 0 0 1 37 23.5V11.5A2.5 2.5 0 0 1 39.5 9ZM69.2 20.5A2.8 2.8 0 1 0 74.8 20.5A2.8 2.8 0 1 0 69.2 20.5ZM75.7 27A2.8 2.8 0 1 0 81.3 27A2.8 2.8 0 1 0 75.7 27ZM69.2 33.5A2.8 2.8 0 1 0 74.8 33.5A2.8 2.8 0 1 0 69.2 33.5ZM62.7 27A2.8 2.8 0 1 0 68.3 27A2.8 2.8 0 1 0 62.7 27Z",
            "M42 12.5H54A1 1 0 0 1 55 13.5V20.5A1 1 0 0 1 54 21.5H42A1 1 0 0 1 41 20.5V13.5A1 1 0 0 1 42 12.5Z"],
        "psp": [
            "M20 15H76A17 17 0 0 1 76 49H20A17 17 0 0 1 20 15ZM8.5 27H17.5M13 22.5V31.5",
            "M10 41A3 3 0 1 0 16 41A3 3 0 1 0 10 41ZM80.7 26.5A2.3 2.3 0 1 0 85.3 26.5A2.3 2.3 0 1 0 80.7 26.5ZM86.2 32A2.3 2.3 0 1 0 90.8 32A2.3 2.3 0 1 0 86.2 32ZM80.7 37.5A2.3 2.3 0 1 0 85.3 37.5A2.3 2.3 0 1 0 80.7 37.5ZM75.2 32A2.3 2.3 0 1 0 79.8 32A2.3 2.3 0 1 0 75.2 32Z",
            "M27.5 19H68.5A1.5 1.5 0 0 1 70 20.5V43.5A1.5 1.5 0 0 1 68.5 45H27.5A1.5 1.5 0 0 1 26 43.5V20.5A1.5 1.5 0 0 1 27.5 19Z"],
        "pce": [
            "M34 48H25A5 5 0 0 1 20 43V9A5 5 0 0 1 25 4H71A5 5 0 0 1 76 9V43A5 5 0 0 1 71 48H62M20 36H76",
            "M31 13H65M31 20H65M31 27H65M67 42h3",
            "M36 42H60A2 2 0 0 1 62 44V58A2 2 0 0 1 60 60H36A2 2 0 0 1 34 58V44A2 2 0 0 1 36 42ZM40 50H56"],
        "ngp": [
            "M23 8H73A18 18 0 0 1 91 26V38A18 18 0 0 1 73 56H23A18 18 0 0 1 5 38V26A18 18 0 0 1 23 8ZM12 32A7 7 0 1 0 26 32A7 7 0 1 0 12 32Z",
            "M34 13H62A5 5 0 0 1 67 18V42A5 5 0 0 1 62 47H34A5 5 0 0 1 29 42V18A5 5 0 0 1 34 13ZM16.5 32A2.5 2.5 0 1 0 21.5 32A2.5 2.5 0 1 0 16.5 32ZM72.2 36A3.8 3.8 0 1 0 79.8 36A3.8 3.8 0 1 0 72.2 36ZM79.2 27A3.8 3.8 0 1 0 86.8 27A3.8 3.8 0 1 0 79.2 27Z",
            "M35 18H61A1 1 0 0 1 62 19V41A1 1 0 0 1 61 42H35A1 1 0 0 1 34 41V19A1 1 0 0 1 35 18Z"],
        "wswan": [
            "M9 13H87A6 6 0 0 1 93 19V47A6 6 0 0 1 87 53H9A6 6 0 0 1 3 47V19A6 6 0 0 1 9 13ZM10.5 40H19.5M15 35.5V44.5",
            "M11.5 24H18.5M15 20.5V27.5M74.5 38A3.5 3.5 0 1 0 81.5 38A3.5 3.5 0 1 0 74.5 38ZM82.5 31A3.5 3.5 0 1 0 89.5 31A3.5 3.5 0 1 0 82.5 31Z",
            "M29.5 19H68.5A1.5 1.5 0 0 1 70 20.5V45.5A1.5 1.5 0 0 1 68.5 47H29.5A1.5 1.5 0 0 1 28 45.5V20.5A1.5 1.5 0 0 1 29.5 19Z"],
        "vb": [
            "M10 8H86Q94 8 94 16V30Q94 38 86 38H62Q57 38 55 33H41Q39 38 34 38H10Q2 38 2 30V16Q2 8 10 8Z",
            "M43 38L37 56M53 38L59 56M28 58H68",
            "M20 23A7 7 0 1 0 34 23A7 7 0 1 0 20 23ZM62 23A7 7 0 1 0 76 23A7 7 0 1 0 62 23Z"],
        "lynx": [
            "M14 7Q24 7 27 14H69Q72 7 82 7Q94 7 94 32Q94 57 82 57Q72 57 69 50H27Q24 57 14 57Q2 57 2 32Q2 7 14 7ZM8.5 32H19.5M14 26.5V37.5",
            "M78.7 26A3.3 3.3 0 1 0 85.3 26A3.3 3.3 0 1 0 78.7 26ZM78.7 38A3.3 3.3 0 1 0 85.3 38A3.3 3.3 0 1 0 78.7 38Z",
            "M32.5 19H63.5A1.5 1.5 0 0 1 65 20.5V43.5A1.5 1.5 0 0 1 63.5 45H32.5A1.5 1.5 0 0 1 31 43.5V20.5A1.5 1.5 0 0 1 32.5 19Z"],
        "a2600": [
            "M24 36H72A4 4 0 0 1 76 40V54A4 4 0 0 1 72 58H24A4 4 0 0 1 20 54V40A4 4 0 0 1 24 36ZM48 8H48A4 4 0 0 1 52 12V32A4 4 0 0 1 48 36H48A4 4 0 0 1 44 32V12A4 4 0 0 1 48 8Z",
            "M28 48H36",
            "M25 36Q25 29 31.5 29Q38 29 38 36Z"],
        "a7800": [
            "M6 56H90L84 30H12Z",
            "M12 30L16 22H80L84 30M22 45h7M33 45h7M56 45h7M67 45h7",
            "M36 8H60A2 2 0 0 1 62 10V22A2 2 0 0 1 60 24H36A2 2 0 0 1 34 22V10A2 2 0 0 1 36 8Z"],
        "arcade": [
            "M27 12H69L70 36H77L79 61H17L19 36H26ZM19 36H77",
            "M34 15H62A2 2 0 0 1 64 17V30A2 2 0 0 1 62 32H34A2 2 0 0 1 32 30V17A2 2 0 0 1 34 15ZM34 47V42M31.5 41A2.5 2.5 0 1 0 36.5 41A2.5 2.5 0 1 0 31.5 41ZM48.5 45A2.5 2.5 0 1 0 53.5 45A2.5 2.5 0 1 0 48.5 45ZM57.5 45A2.5 2.5 0 1 0 62.5 45A2.5 2.5 0 1 0 57.5 45ZM43 51H53A1 1 0 0 1 54 52V56A1 1 0 0 1 53 57H43A1 1 0 0 1 42 56V52A1 1 0 0 1 43 51Z",
            "M27 3H69A2 2 0 0 1 71 5V10A2 2 0 0 1 69 12H27A2 2 0 0 1 25 10V5A2 2 0 0 1 27 3Z"],
        "pokemini": [
            "M48 4Q67 4 69 30Q69 60 48 60Q27 60 27 30Q29 4 48 4Z",
            "M39 14H57A3 3 0 0 1 60 17V29A3 3 0 0 1 57 32H39A3 3 0 0 1 36 29V17A3 3 0 0 1 39 14ZM40 50A3 3 0 1 0 46 50A3 3 0 1 0 40 50Z",
            "M41 17.5H55A1 1 0 0 1 56 18.5V27.5A1 1 0 0 1 55 28.5H41A1 1 0 0 1 40 27.5V18.5A1 1 0 0 1 41 17.5ZM49.5 42A4.5 4.5 0 1 0 58.5 42A4.5 4.5 0 1 0 49.5 42Z"],
        "3do": [
            "M22 26H8A4 4 0 0 0 4 30V52A4 4 0 0 0 8 56H88A4 4 0 0 0 92 52V30A4 4 0 0 0 88 26H74M4 46H92",
            "M64 51h8M76 51h8M13 36A3 3 0 1 0 19 36A3 3 0 1 0 13 36Z",
            "M25 14H71A3 3 0 0 1 74 17V33A3 3 0 0 1 71 36H25A3 3 0 0 1 22 33V17A3 3 0 0 1 25 14Z"],
        "pad": [
            "M24 14H72Q88 14 92 34Q96 52 84 54Q76 56 70 46H26Q20 56 12 54Q0 52 4 34Q8 14 24 14ZM20 30H32M26 24V36",
            "M42 26h4M50 26h4",
            "M68.2 23.5A2.8 2.8 0 1 0 73.8 23.5A2.8 2.8 0 1 0 68.2 23.5ZM74.7 30A2.8 2.8 0 1 0 80.3 30A2.8 2.8 0 1 0 74.7 30ZM68.2 36.5A2.8 2.8 0 1 0 73.8 36.5A2.8 2.8 0 1 0 68.2 36.5ZM61.7 30A2.8 2.8 0 1 0 67.3 30A2.8 2.8 0 1 0 61.7 30Z"]
    })
    readonly property var parts: art[kind]

    readonly property real boxWidth: 96
    readonly property real boxHeight: 64
    readonly property real factor: width > 0 && height > 0
        ? Math.min(width / boxWidth, height / boxHeight) : 1

    implicitWidth: boxWidth
    implicitHeight: boxHeight

    Shape {
        width: root.boxWidth
        height: root.boxHeight
        anchors.centerIn: parent
        antialiasing: true
        // The curve renderer keeps scaled edges smooth (Qt 6.7+).
        preferredRendererType: Shape.CurveRenderer
        transform: Scale {
            origin.x: root.boxWidth / 2
            origin.y: root.boxHeight / 2
            xScale: root.factor
            yScale: root.factor
        }

        ShapePath {
            fillColor: root.fill
            strokeColor: root.color
            strokeWidth: 2.5
            joinStyle: ShapePath.RoundJoin
            capStyle: ShapePath.RoundCap
            PathSvg { path: root.parts[2] }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: root.color
            strokeWidth: 3
            joinStyle: ShapePath.RoundJoin
            capStyle: ShapePath.RoundCap
            PathSvg { path: root.parts[0] }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: root.color
            strokeWidth: 2.5
            joinStyle: ShapePath.RoundJoin
            capStyle: ShapePath.RoundCap
            PathSvg { path: root.parts[1] }
        }
    }
}
