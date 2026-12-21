import QtQuick
import Konsolos.System
import Konsolos.Common
import "Format.js" as Fmt

// Genel: 3x2 kart, odak halkası kartlar arasında gezer.
Item {
    id: root

    required property var stats
    property int cardIndex: 0

    readonly property color appColor: Theme.appColor("system")

    readonly property string throttleText: {
        if (!root.stats)
            return qsTr("kısma yok")
        var text = String(root.stats.throttledText)
        return text.length > 0 ? text : qsTr("kısma yok")
    }

    // Arka uç, SoC kısılmadan çalışırken "kısma yok" bildirir.
    readonly property bool throttleOk: root.throttleText.toLowerCase().indexOf("yok") >= 0

    readonly property real memoryRatio:
        Fmt.ratio(root.stats ? root.stats.memoryUsedMb : 0, root.stats ? root.stats.memoryTotalMb : 0)

    readonly property real batteryRatio:
        root.stats && root.stats.batteryPresent ? Math.max(0, Math.min(1, root.stats.batteryPercent / 100)) : 0

    readonly property var storageRows: root.stats ? root.stats.storage : []

    readonly property string updateText: {
        if (!root.stats)
            return "…"
        var pending = root.stats.pendingUpdates
        if (pending < 0)
            return "…"
        if (pending === 0)
            return qsTr("güncel")
        return qsTr("%1 paket bekliyor").arg(pending)
    }

    readonly property color updateTone:
        root.stats && root.stats.pendingUpdates > 0 ? Theme.accent : Theme.muted

    Grid {
        id: grid
        anchors { fill: parent; margins: 8 }
        columns: 3
        rowSpacing: 8
        columnSpacing: 8

        readonly property real cellWidth: (width - 2 * columnSpacing) / 3
        readonly property real cellHeight: (height - rowSpacing) / 2

        StatCard {
            width: grid.cellWidth
            height: grid.cellHeight
            title: qsTr("İŞLEMCİ")
            value: "%" + Fmt.num(root.stats.cpuTotal, 0)
            unit: Fmt.num(root.stats.frequencyGhz, 2) + " GHz"
            focused: root.cardIndex === 0

            CoreBars {
                width: parent.width
                usage: root.stats.cpuUsage
            }

            Text {
                text: qsTr("yük %1 · %2 · %3")
                      .arg(Fmt.num(root.stats.load1, 2))
                      .arg(Fmt.num(root.stats.load5, 2))
                      .arg(Fmt.num(root.stats.load15, 2))
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        StatCard {
            width: grid.cellWidth
            height: grid.cellHeight
            title: qsTr("SICAKLIK")
            value: Fmt.num(root.stats.temperature, 1) + "°"
            unit: root.throttleText
            unitColor: root.throttleOk ? Theme.ok : Theme.accent
            focused: root.cardIndex === 1

            Sparkline {
                width: parent.width
                height: 34
                values: root.stats.temperatureHistory
            }

            Text {
                text: root.stats.fanPercent >= 0
                      ? qsTr("fan %1% · sınır 85°C").arg(root.stats.fanPercent)
                      : qsTr("sınır 85°C")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        StatCard {
            width: grid.cellWidth
            height: grid.cellHeight
            title: qsTr("BELLEK")
            value: Fmt.num(root.stats.memoryUsedMb, 0)
            unit: "/ " + Fmt.num(root.stats.memoryTotalMb, 0) + " MB"
            focused: root.cardIndex === 2

            Rectangle {
                width: parent.width
                height: 8
                radius: 4
                color: Theme.border

                Rectangle {
                    width: parent.width * root.memoryRatio
                    height: parent.height
                    radius: 4
                    color: root.appColor
                }
            }

            Text {
                text: qsTr("önbellek %1 MB").arg(Fmt.num(root.stats.memoryCacheMb, 0))
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }

            Text {
                text: qsTr("zram %1 / %2 MB")
                      .arg(Fmt.num(root.stats.swapUsedMb, 0))
                      .arg(Fmt.num(root.stats.swapTotalMb, 0))
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        StatCard {
            width: grid.cellWidth
            height: grid.cellHeight
            title: qsTr("PİL")
            badge: ""
            value: root.stats.batteryPresent ? "%" + Fmt.num(root.stats.batteryPercent, 0) : "—"
            unit: root.stats.batteryPresent ? root.stats.batteryStatus : ""
            focused: root.cardIndex === 3

            Rectangle {
                width: parent.width
                height: 8
                radius: 4
                color: Theme.border
                visible: root.stats.batteryPresent

                Rectangle {
                    width: parent.width * root.batteryRatio
                    height: parent.height
                    radius: 4
                    color: root.batteryRatio > 0.2 ? Theme.ok : Theme.danger
                }
            }

            Text {
                visible: root.stats.batteryPresent
                text: qsTr("%1 · %2 W")
                      .arg(root.stats.batteryStatus)
                      .arg(Fmt.num(root.stats.batteryPowerW, 1))
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }

            Text {
                visible: !root.stats.batteryPresent
                width: parent.width
                wrapMode: Text.WordWrap
                text: qsTr("Bu cihaz pil yüzdesini yazılıma bildirmiyor. Şarj durumu için karttaki LED'lere bakın.")
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 11 }
            }
        }

        StatCard {
            width: grid.cellWidth
            height: grid.cellHeight
            title: qsTr("DEPOLAMA")
            focused: root.cardIndex === 4

            Column {
                width: parent.width
                spacing: 6

                Repeater {
                    model: root.storageRows

                    delegate: Column {
                        id: disk

                        required property int index
                        required property var modelData

                        readonly property var entry: modelData ? modelData : ({})
                        readonly property string diskName:
                            Fmt.field(disk.entry, "name", Fmt.field(disk.entry, "mount", ""))
                        readonly property real usedGb:
                            Number(Fmt.field(disk.entry, "usedGb", Fmt.field(disk.entry, "used", 0)))
                        readonly property real totalGb:
                            Number(Fmt.field(disk.entry, "totalGb", Fmt.field(disk.entry, "total", 0)))
                        readonly property string usedText: String(Fmt.field(disk.entry, "usedText", ""))
                        readonly property string totalText: String(Fmt.field(disk.entry, "totalText", ""))
                        readonly property string sizeText:
                            disk.usedText.length > 0 && disk.totalText.length > 0
                            ? disk.usedText + " / " + disk.totalText
                            : Fmt.num(disk.usedGb, 0) + " / " + Fmt.num(disk.totalGb, 0) + " GB"
                        readonly property real diskRatio: Fmt.ratio(disk.usedGb, disk.totalGb)

                        width: parent ? parent.width : 0
                        spacing: 3

                        Row {
                            id: diskLine
                            width: parent.width
                            spacing: 6

                            Text {
                                width: Math.max(20, diskLine.width - diskValue.implicitWidth - diskLine.spacing)
                                elide: Text.ElideRight
                                text: disk.diskName
                                color: Theme.text
                                font { family: Theme.mono; pixelSize: 11 }
                            }

                            Text {
                                id: diskValue
                                text: disk.sizeText
                                color: Theme.muted
                                font { family: Theme.mono; pixelSize: 11 }
                            }
                        }

                        Rectangle {
                            width: parent.width
                            height: 6
                            radius: 3
                            color: Theme.border

                            Rectangle {
                                width: parent.width * disk.diskRatio
                                height: parent.height
                                radius: 3
                                color: root.appColor
                            }
                        }
                    }
                }
            }
        }

        StatCard {
            width: grid.cellWidth
            height: grid.cellHeight
            title: qsTr("OTURUM")
            focused: root.cardIndex === 5

            Column {
                width: parent.width
                spacing: 4

                Repeater {
                    model: [
                        { "name": qsTr("Açık"), "text": root.stats.uptimeText, "tone": Theme.text },
                        { "name": qsTr("Çekirdek"), "text": root.stats.kernelText, "tone": Theme.text },
                        { "name": qsTr("Güncel."), "text": root.updateText, "tone": root.updateTone }
                    ]

                    delegate: Row {
                        required property var modelData

                        width: parent ? parent.width : 0
                        spacing: 6

                        Text {
                            width: 58
                            elide: Text.ElideRight
                            text: modelData.name
                            color: Theme.muted
                            font { family: Theme.mono; pixelSize: 11 }
                        }

                        Text {
                            width: Math.max(20, (parent ? parent.width : 0) - 58 - 6)
                            elide: Text.ElideRight
                            text: modelData.text
                            color: modelData.tone
                            font { family: Theme.mono; pixelSize: 11 }
                        }
                    }
                }
            }
        }
    }
}
