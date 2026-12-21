pragma Singleton
import QtQuick

// Shared colours and metrics for the shell and every Konsolos app.
QtObject {
    readonly property int screenWidth: 640
    readonly property int screenHeight: 480

    // Terminal palette
    readonly property color bg: "#0D1013"
    readonly property color panel: "#161B21"
    readonly property color panelActive: "#1E1A10"
    readonly property color border: "#262E37"
    readonly property color divider: "#222A33"
    readonly property color bar: "#111519"
    readonly property color keycap: "#2A323C"
    readonly property color text: "#E6EDF3"
    readonly property color textSoft: "#C9D1D9"
    readonly property color textDim: "#A9B4BF"
    readonly property color muted: "#8B98A5"
    readonly property color accent: "#F5A524"
    readonly property color accentSoft: "#C7B48A"
    readonly property color danger: "#FF7B72"
    readonly property color ok: "#3FB950"
    readonly property color blue: "#58A6FF"
    readonly property color sky: "#79C0FF"
    readonly property color violet: "#D2A8FF"

    // Dark tints used behind selected items and chips
    readonly property color sheetBg: "#12161B"
    readonly property color chipBg: "#12301C"
    readonly property color chipText: "#7EE29A"
    readonly property color dangerTint: "#2A1514"
    readonly property color scrim: Qt.rgba(8 / 255, 10 / 255, 12 / 255, 0.72)

    // Console palette
    readonly property color retroBg: "#121428"
    readonly property color retroPanel: "#1C1F3D"
    readonly property color retroAccent: "#FF6B4A"
    readonly property color retroAccentText: "#1A0E0A"
    readonly property color retroAccentSoft: "#FF8A6E"
    readonly property color retroExit: "#FF9C86"
    readonly property color retroText: "#F4F1EA"
    readonly property color retroQuiet: "#A7AACB"
    readonly property color retroSoft: "#C9CBE3"
    readonly property color retroChip: "#2E3260"
    readonly property color retroBar: "#0C0E1F"
    readonly property color retroDim: "#4A4E7A"
    readonly property color retroThumb: "#3B3F72"
    readonly property color retroTeal: "#2EC4B6"
    readonly property color retroStar: "#FFB547"
    readonly property color retroScrim: Qt.rgba(8 / 255, 9 / 255, 22 / 255, 0.66)

    readonly property string mono: "JetBrains Mono"
    readonly property string sans: "Inter"
    readonly property string display: "Space Grotesk"

    readonly property int statusBarHeight: 24
    readonly property int hintBarHeight: 32
    readonly property int kHintBarHeight: 30
    readonly property int appHeaderHeight: 40
    readonly property int rowHeight: 46
    readonly property int fieldHeight: 34
    readonly property int keyChipHeight: 18
    readonly property int retroStatusBarHeight: 28
    readonly property int retroHintBarHeight: 34
    readonly property int radius: 14

    // Accent colour of an app; "home" and unknown kinds fall back to the terminal accent.
    function appColor(kind) {
        switch (kind) {
        case "ssh":
            return blue
        case "files":
            return ok
        case "system":
            return violet
        case "network":
            return sky
        case "console":
            return danger
        case "media":
            return "#5EF2D6"
        case "pins":
            return "#FFA657"
        default:
            return accent
        }
    }

    // Dark tint painted behind a selected row of that app.
    function appTint(kind) {
        switch (kind) {
        case "ssh":
            return "#0F1B2B"
        case "files":
            return "#102016"
        case "system":
            return "#1C1626"
        case "network":
            return "#101C2A"
        case "console":
            return dangerTint
        case "media":
            return "#0B1E1B"
        case "pins":
            return "#2A1D0E"
        default:
            return "#1E1A10"
        }
    }
}
