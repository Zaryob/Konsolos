import QtQuick
import PT35

// Terminal ana ekranı: başlık, sistem rozetleri ve 3x2 uygulama ızgarası.
FocusScope {
    id: root
    property SystemInfo info
    property var apps: []
    property var windowCounts: ({})   // apps.json kimliği -> açık pencere sayısı
    property var crashed: ({})        // apps.json kimliği -> true (çöktü)
    signal launchRequested(var app)

    function subtitleFor(app) {
        if (crashed && crashed[app.id]) return "çöktü"
        const n = windowCounts[app.id] || 0
        if (n > 0) return n + " pencere açık"
        if (!info) return app.subtitle || ""
        switch (app.id) {
        case "files": return "~/ · " + info.diskFreeGb.toFixed(0) + " GB boş"
        case "network": return info.ipAddress ? info.networkName + " · " + info.ipAddress : "bağlı değil"
        case "system": return "CPU " + info.cpuTemp.toFixed(0) + "°C · RAM %" + info.ramPercent
        default: return app.subtitle || ""
        }
    }

    Keys.onPressed: (event) => {
        const n = event.key - Qt.Key_1
        if (n >= 0 && n < grid.count && event.modifiers === Qt.NoModifier) {
            grid.currentIndex = n
            root.launchRequested(root.apps[n])
            event.accepted = true
        }
    }

    Item {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16; topMargin: 14 }
        height: 52

        Column {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            Row {
                spacing: 8
                Text {
                    text: root.info ? root.info.hostName : "pt35"
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 22; bold: true; letterSpacing: -0.5 }
                }
                Text {
                    text: "~"
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 22 }
                }
            }
            Text {
                text: root.info ? root.info.model + " · çalışma süresi " + root.info.uptimeText : ""
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 12 }
            }
        }

        Row {
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 8
            Repeater {
                model: root.info ? ["CPU " + root.info.cpuTemp.toFixed(0) + "°C",
                                    "RAM %" + root.info.ramPercent,
                                    "Disk %" + root.info.diskPercent] : []
                Rectangle {
                    required property string modelData
                    height: 28; width: chip.implicitWidth + 20; radius: 8
                    color: Theme.panel; border.color: Theme.border
                    Text {
                        id: chip
                        anchors.centerIn: parent
                        text: modelData
                        color: Theme.text
                        font { family: Theme.mono; pixelSize: 12 }
                    }
                }
            }
        }
    }

    GridView {
        id: grid
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom
                  leftMargin: 16; rightMargin: 4; topMargin: 14; bottomMargin: 2 }
        cellWidth: Math.floor(width / 3)
        cellHeight: Math.floor(height / 2)
        interactive: false
        focus: true
        keyNavigationWraps: true
        model: root.apps
        delegate: Item {
            required property var modelData
            required property int index
            width: grid.cellWidth; height: grid.cellHeight
            AppTile {
                anchors { fill: parent; rightMargin: 12; bottomMargin: 12 }
                number: index + 1
                title: modelData.title
                subtitle: root.subtitleFor(modelData)
                alert: root.subtitleFor(modelData) === "çöktü"
                icon: modelData.icon
                iconColor: modelData.color
                current: grid.currentIndex === index
                onActivated: { grid.currentIndex = index; root.launchRequested(modelData) }
            }
        }
        Keys.onReturnPressed: root.launchRequested(root.apps[currentIndex])
        Keys.onEnterPressed: root.launchRequested(root.apps[currentIndex])
        Keys.onSpacePressed: root.launchRequested(root.apps[currentIndex])
    }
}
