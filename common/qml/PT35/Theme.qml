pragma Singleton
import QtQuick

// PocketTerm35 tasarımlarındaki renk ve yazı ölçüleri.
// Terminal tarafı: koyu zemin + amber vurgu, JetBrains Mono.
// Konsol tarafı: lacivert zemin + mercan vurgu, Space Grotesk / Inter.
QtObject {
    readonly property int screenWidth: 640
    readonly property int screenHeight: 480

    // Terminal paleti
    readonly property color bg: "#0D1013"
    readonly property color panel: "#161B21"
    readonly property color panelActive: "#1E1A10"
    readonly property color border: "#262E37"
    readonly property color divider: "#222A33"
    readonly property color bar: "#111519"
    readonly property color keycap: "#2A323C"
    readonly property color text: "#E6EDF3"
    readonly property color textSoft: "#C9D1D9"
    readonly property color muted: "#8B98A5"
    readonly property color accent: "#F5A524"
    readonly property color accentSoft: "#C7B48A"
    readonly property color danger: "#FF7B72"
    readonly property color ok: "#3FB950"
    readonly property color blue: "#58A6FF"
    readonly property color sky: "#79C0FF"
    readonly property color violet: "#D2A8FF"

    // Konsol paleti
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
    readonly property int retroStatusBarHeight: 28
    readonly property int retroHintBarHeight: 34
    readonly property int radius: 14
}
