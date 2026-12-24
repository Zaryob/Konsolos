pragma Singleton
import QtQuick
import Konsolos.Common

// Shared colours and metrics for the shell and every Konsolos app.
QtObject {
    readonly property int screenWidth: 640
    readonly property int screenHeight: 480

    readonly property bool dark: ThemeStore.dark

    // Terminal palette
    readonly property color bg: ThemeStore.colors.bg
    readonly property color panel: ThemeStore.colors.panel
    readonly property color panelActive: ThemeStore.colors.panelActive
    readonly property color border: ThemeStore.colors.border
    readonly property color divider: ThemeStore.colors.divider
    readonly property color bar: ThemeStore.colors.bar
    readonly property color keycap: ThemeStore.colors.keycap
    readonly property color raised: ThemeStore.colors.raised
    readonly property color text: ThemeStore.colors.text
    readonly property color textSoft: ThemeStore.colors.textSoft
    readonly property color textDim: ThemeStore.colors.textDim
    readonly property color muted: ThemeStore.colors.muted
    readonly property color inactive: ThemeStore.colors.inactive
    readonly property color faint: ThemeStore.colors.faint
    readonly property color ink: ThemeStore.colors.ink
    readonly property color accent: ThemeStore.colors.accent
    readonly property color accentSoft: ThemeStore.colors.accentSoft
    readonly property color accentTint: ThemeStore.colors.accentTint
    readonly property color accentText: ThemeStore.colors.accentText
    readonly property color danger: ThemeStore.colors.danger
    readonly property color dangerBorder: ThemeStore.colors.dangerBorder
    readonly property color ok: ThemeStore.colors.ok
    readonly property color blue: ThemeStore.colors.blue
    readonly property color sky: ThemeStore.colors.sky
    readonly property color violet: ThemeStore.colors.violet
    readonly property color orange: ThemeStore.colors.orange
    readonly property color yellow: ThemeStore.colors.yellow
    readonly property color pink: ThemeStore.colors.pink
    readonly property color teal: ThemeStore.colors.teal

    // Dark tints used behind selected items and chips
    readonly property color sheetBg: ThemeStore.colors.sheetBg
    readonly property color chipBg: ThemeStore.colors.chipBg
    readonly property color chipText: ThemeStore.colors.chipText
    readonly property color dangerTint: ThemeStore.colors.dangerTint
    readonly property color warnTint: ThemeStore.colors.warnTint
    readonly property color warnText: ThemeStore.colors.warnText
    readonly property color warnBorder: ThemeStore.colors.warnBorder
    readonly property color infoTint: ThemeStore.colors.infoTint
    readonly property color infoText: ThemeStore.colors.infoText
    readonly property color scrim: Qt.rgba(8 / 255, 10 / 255, 12 / 255, 0.72)

    // Console palette
    readonly property color retroBg: ThemeStore.colors.retroBg
    readonly property color retroPanel: ThemeStore.colors.retroPanel
    readonly property color retroAccent: ThemeStore.colors.retroAccent
    readonly property color retroAccentText: ThemeStore.colors.retroAccentText
    readonly property color retroAccentSoft: ThemeStore.colors.retroAccentSoft
    readonly property color retroAccentLight: ThemeStore.colors.retroAccentLight
    readonly property color retroExit: ThemeStore.colors.retroExit
    readonly property color retroText: ThemeStore.colors.retroText
    readonly property color retroQuiet: ThemeStore.colors.retroQuiet
    readonly property color retroSoft: ThemeStore.colors.retroSoft
    readonly property color retroChip: ThemeStore.colors.retroChip
    readonly property color retroBar: ThemeStore.colors.retroBar
    readonly property color retroDim: ThemeStore.colors.retroDim
    readonly property color retroThumb: ThemeStore.colors.retroThumb
    readonly property color retroTeal: ThemeStore.colors.retroTeal
    readonly property color retroTealText: ThemeStore.colors.retroTealText
    readonly property color retroStar: ThemeStore.colors.retroStar
    readonly property color retroScrim: Qt.rgba(8 / 255, 9 / 255, 22 / 255, 0.66)

    readonly property string mono: "JetBrains Mono"
    readonly property string sans: "Inter"
    // Not a Debian package, so it comes with the module.
    readonly property string display: displayFont.name
    readonly property FontLoader displayFont: FontLoader {
        source: "qrc:/qt/qml/Konsolos/Common/fonts/SpaceGrotesk.ttf"
    }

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
        case "retro":
            return danger
        case "media":
            return teal
        case "pins":
            return orange
        case "store":
            return pink
        case "settings":
            return yellow
        default:
            return accent
        }
    }

    // Tint painted behind a selected row of that app.
    function appTint(kind) {
        switch (kind) {
        case "ssh":
            return ThemeStore.colors.tintSsh
        case "files":
            return ThemeStore.colors.tintFiles
        case "system":
            return ThemeStore.colors.tintSystem
        case "network":
            return ThemeStore.colors.tintNetwork
        case "console":
        case "retro":
            return dangerTint
        case "media":
            return ThemeStore.colors.tintMedia
        case "pins":
            return ThemeStore.colors.tintPins
        case "store":
            return ThemeStore.colors.tintStore
        default:
            return panelActive
        }
    }
}
