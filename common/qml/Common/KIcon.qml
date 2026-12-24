import QtQuick
import QtQuick.Shapes

// The line icons of the design (24x24 view box, 2 px strokes).
Item {
    id: root
    property string name: "terminal"
    property color color: Theme.accent
    property real size: 30

    // False for an unknown name; nothing is drawn then.
    readonly property bool available: root.paths[root.name] !== undefined

    width: size
    height: size
    layer.enabled: true
    layer.samples: 4

    readonly property var paths: ({
        "home":     "M3 11 L12 3 L21 11 M5 9 V21 H19 V9",
        "terminal": "M4 17 L10 11 L4 5 M12 19 L20 19",
        "server":   "M4 3 H20 A2 2 0 0 1 22 5 V9 A2 2 0 0 1 20 11 H4 A2 2 0 0 1 2 9 V5 A2 2 0 0 1 4 3 Z M4 13 H20 A2 2 0 0 1 22 15 V19 A2 2 0 0 1 20 21 H4 A2 2 0 0 1 2 19 V15 A2 2 0 0 1 4 13 Z M6 7 L6.01 7 M6 17 L6.01 17",
        "folder":   "M3 7 A2 2 0 0 1 5 5 H9 L11 7 H19 A2 2 0 0 1 21 9 V17 A2 2 0 0 1 19 19 H5 A2 2 0 0 1 3 17 Z",
        "file":     "M14 2 H6 A2 2 0 0 0 4 4 V20 A2 2 0 0 0 6 22 H18 A2 2 0 0 0 20 20 V8 Z M14 2 V8 H20",
        "copy":     "M9 9 H17 A2 2 0 0 1 19 11 V20 A2 2 0 0 1 17 22 H9 A2 2 0 0 1 7 20 V11 A2 2 0 0 1 9 9 Z M5 15 H4 A2 2 0 0 1 2 13 V4 A2 2 0 0 1 4 2 H13 A2 2 0 0 1 15 4 V5",
        "cut":      "M6 3 A3 3 0 1 0 6 9 A3 3 0 1 0 6 3 Z M6 15 A3 3 0 1 0 6 21 A3 3 0 1 0 6 15 Z M20 4 L8.1 15.9 M14.5 14.5 L20 20 M8.1 8.1 L12 12",
        "paste":    "M16 4 H18 A2 2 0 0 1 20 6 V20 A2 2 0 0 1 18 22 H6 A2 2 0 0 1 4 20 V6 A2 2 0 0 1 6 4 H8 M9 2 H15 V6 H9 Z",
        "gear":     "M12 9 A3 3 0 0 1 12 15 A3 3 0 0 1 12 9 Z M12 3 V6 M12 18 V21 M3 12 H6 M18 12 H21 M5.6 5.6 L7.8 7.8 M16.2 16.2 L18.4 18.4 M5.6 18.4 L7.8 16.2 M16.2 7.8 L18.4 5.6",
        "rename":   "M12 20 H21 M16.5 3.5 A2.1 2.1 0 0 1 19.5 6.5 L7 19 L3 20 L4 16 Z",
        "archive":  "M21 8 V21 H3 V8 M1 3 H23 V8 H1 Z M10 12 H14",
        "trash":    "M3 6 H21 M5 6 L6 21 H18 L19 6 M10 11 V17 M14 11 V17 M9 6 V3 H15 V6",
        "eject":    "M12 5 L19 14 H5 Z M5 19 H19",
        "activity": "M22 12 H18 L15 21 L9 3 L6 12 H2",
        "wifi":     "M2 8.5 A15 15 0 0 1 22 8.5 M5 12 A10 10 0 0 1 19 12 M8.5 15.5 A5 5 0 0 1 15.5 15.5 M12 19 L12.01 19",
        "gamepad":  "M8 6 H16 A6 6 0 0 1 16 18 H8 A6 6 0 0 1 8 6 Z M6 12 H10 M8 10 V14 M15 12 L15.01 12 M18 10 L18.01 10",
        "power":    "M12 2 V12 M18.36 6.64 A9 9 0 1 1 5.64 6.64",
        "logout":   "M9 21 H5 A2 2 0 0 1 3 19 V5 A2 2 0 0 1 5 3 H9 M16 17 L21 12 L16 7 M21 12 H9",
        "refresh":  "M23 4 V10 H17 M20.49 15 A9 9 0 1 1 18.36 5.64 L23 10",
        "lock":     "M7 11 H17 A2 2 0 0 1 19 13 V19 A2 2 0 0 1 17 21 H7 A2 2 0 0 1 5 19 V13 A2 2 0 0 1 7 11 Z M8 11 V7 A4 4 0 0 1 16 7 V11",
        "search":   "M10.5 3 A7.5 7.5 0 1 0 10.5 18 A7.5 7.5 0 1 0 10.5 3 Z M16 16 L21 21",
        "eye":      "M1 12 C5 4 19 4 23 12 C19 20 5 20 1 12 Z M12 9 A3 3 0 1 0 12 15 A3 3 0 1 0 12 9 Z",
        "ethernet": "M3 8 H21 V14 H17 L15 18 H9 L7 14 H3 Z M7 11 L7.01 11 M11 11 L11.01 11 M15 11 L15.01 11 M19 11 L19.01 11",
        "bluetooth": "M7 7 L17 17 L12 22 V2 L17 7 L7 17",
        "shield":   "M12 22 S4 18 4 12 V5 L12 2 L20 5 V12 C20 18 12 22 12 22",
        "usb":      "M12 21 V4 M9 7 L12 3 L15 7 M12 14 L6 10 M4 8 A2 2 0 1 0 8 8 A2 2 0 1 0 4 8 M12 18 L18 16 M16 12 H20 V16 H16 Z",
        "audio":    "M3 15 V12 A9 9 0 0 1 21 12 V15 M3 14 H6 A2 2 0 0 1 8 16 V19 A2 2 0 0 1 6 21 H3 Z M21 14 H18 A2 2 0 0 0 16 16 V19 A2 2 0 0 0 18 21 H21 Z",
        "audio-off": "M3 15 V12 A9 9 0 0 1 5.2 6.1 M8.6 3.7 A9 9 0 0 1 21 12 V15 M3 14 H6 A2 2 0 0 1 8 16 V19 A2 2 0 0 1 6 21 H3 Z M21 14 H18 A2 2 0 0 0 16 16 M2 2 L22 22",
        "speaker":  "M7 2 H17 A2 2 0 0 1 19 4 V20 A2 2 0 0 1 17 22 H7 A2 2 0 0 1 5 20 V4 A2 2 0 0 1 7 2 Z M12 10 A4 4 0 1 0 12 18 A4 4 0 1 0 12 10 Z M12 6 L12.01 6",
        "help":     "M12 2 A10 10 0 1 0 12 22 A10 10 0 1 0 12 2 Z M9 9 A3 3 0 0 1 15 9.5 C15 11.5 12 12 12 14 M12 17 L12.01 17",
        "warning":  "M12 3 L22 20 H2 Z M12 9 V14 M12 17 L12.01 17",
        "keyboard": "M4 6 H20 A2 2 0 0 1 22 8 V16 A2 2 0 0 1 20 18 H4 A2 2 0 0 1 2 16 V8 A2 2 0 0 1 4 6 Z M6 10 L6.01 10 M10 10 L10.01 10 M14 10 L14.01 10 M18 10 L18.01 10 M6 14 L6.01 14 M18 14 L18.01 14 M9 14 H15",
        "mouse":    "M12 2 A7 7 0 0 1 19 9 V15 A7 7 0 0 1 12 22 A7 7 0 0 1 5 15 V9 A7 7 0 0 1 12 2 Z M12 6 V10",
        "phone":    "M7 2 H17 A2 2 0 0 1 19 4 V20 A2 2 0 0 1 17 22 H7 A2 2 0 0 1 5 20 V4 A2 2 0 0 1 7 2 Z M12 18 L12.01 18",
        "computer": "M4 4 H20 A2 2 0 0 1 22 6 V14 A2 2 0 0 1 20 16 H4 A2 2 0 0 1 2 14 V6 A2 2 0 0 1 4 4 Z M12 16 V20 M8 20 H16",
        "battery":  "M3 7 H17 A2 2 0 0 1 19 9 V15 A2 2 0 0 1 17 17 H3 A2 2 0 0 1 1 15 V9 A2 2 0 0 1 3 7 Z M23 11 V13 M5 11 V13",
        "thermometer": "M14 14.8 V4 A2 2 0 0 0 10 4 V14.8 A4 4 0 1 0 14 14.8 Z M12 12 V17",
        "bell":     "M6 8 A6 6 0 0 1 18 8 C18 15 21 17 21 17 H3 S6 15 6 8 M10 21 A2 2 0 0 0 14 21",
        "music":    "M9 18 V5 L21 3 V16 M9 18 A3 3 0 1 1 3 18 A3 3 0 1 1 9 18 Z M21 16 A3 3 0 1 1 15 16 A3 3 0 1 1 21 16 Z",
        "volume":   "M4 9 V15 H8 L13 19 V5 L8 9 Z M16 9 A4 4 0 0 1 16 15 M18.5 6 A8 8 0 0 1 18.5 18",
        "sun": "M16 12 A4 4 0 1 1 8 12 A4 4 0 1 1 16 12 Z M12 2 V4 M12 20 V22 M2 12 H4 M20 12 H22 M4.9 4.9 L6.3 6.3 M17.7 17.7 L19.1 19.1 M4.9 19.1 L6.3 17.7 M17.7 6.3 L19.1 4.9",
        "volume-off": "M4 9 V15 H8 L13 19 V5 L8 9 Z M17 9 L22 15 M22 9 L17 15",
        "chip":     "M7 7 H17 V17 H7 Z M10 10 H14 V14 H10 Z M9 3 V7 M15 3 V7 M9 17 V21 M15 17 V21 M3 9 H7 M3 15 H7 M17 9 H21 M17 15 H21",
        "pen":      "M17 3 A2.8 2.8 0 0 1 21 7 L7.5 20.5 L2 22 L3.5 16.5 Z M15 5 L19 9",
        "grid":     "M4 4 H10 V10 H4 Z M14 4 H20 V10 H14 Z M4 14 H10 V20 H4 Z M14 14 H20 V20 H14 Z",
        "sliders":  "M4 6 H13 M17 6 H20 M4 12 H7 M11 12 H20 M4 18 H15 M19 18 H20 M17 6 A2 2 0 1 1 13 6 A2 2 0 1 1 17 6 Z M11 12 A2 2 0 1 1 7 12 A2 2 0 1 1 11 12 Z M19 18 A2 2 0 1 1 15 18 A2 2 0 1 1 19 18 Z",
        "store":    "M5 8 H19 L20 21 H4 Z M9 11 V7 A3 3 0 0 1 15 7 V11"
    })

    Shape {
        anchors.centerIn: parent
        width: 24; height: 24
        scale: root.size / 24
        visible: root.available
        ShapePath {
            strokeColor: root.color
            strokeWidth: 2
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: root.available ? root.paths[root.name] : "" }
        }
    }
}
