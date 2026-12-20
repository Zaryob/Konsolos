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
    readonly property color retroText: "#F4F1EA"

    readonly property string mono: "JetBrains Mono"
    readonly property string sans: "Inter"
    readonly property string display: "Space Grotesk"

    readonly property int statusBarHeight: 24
    readonly property int hintBarHeight: 32
    readonly property int radius: 14
}
