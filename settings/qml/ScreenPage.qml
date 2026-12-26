import QtQuick
import Konsolos.Common

// Brightness, the screen saver, and when the screen goes off.
SettingList {
    id: page

    readonly property var savers: [
        { "id": "", "name": qsTr("kapalı") },
        { "id": "clock", "name": qsTr("Saat") },
        { "id": "stars", "name": qsTr("Yıldızlar") },
        { "id": "rain", "name": qsTr("Kod yağmuru") }
    ]
    readonly property var saverTimes: [1, 2, 5, 10, 15, 30]
    readonly property var offTimes: [0, 1, 2, 5, 10, 15, 30, 60]

    function minutes(n) { return n > 0 ? qsTr("%1 dk").arg(n) : qsTr("hiçbir zaman") }

    // The next of `list` in that direction, also from a value that was written by hand.
    function step(list, value, direction) {
        const more = direction > 0 ? list.filter((v) => v > value) : list.filter((v) => v < value).reverse()
        return more.length > 0 ? more[0] : value
    }

    rows: [
        DisplaySettings.brightness >= 0
            ? { "id": "brightness", "title": qsTr("Parlaklık"), "percent": DisplaySettings.brightness,
                "value": qsTr("%%1").arg(DisplaySettings.brightness) } : null,
        { "id": "saver", "title": qsTr("Ekran koruyucu"),
          "value": (page.savers.find((s) => s.id === DisplaySettings.saver) || page.savers[0]).name },
        DisplaySettings.saver !== ""
            ? { "id": "saverTime", "title": qsTr("Koruyucu başlasın"), "hint": qsTr("dokunulmadan geçen süre"),
                "value": page.minutes(DisplaySettings.saverMinutes) } : null,
        { "id": "off", "title": qsTr("Ekran kapansın"), "hint": qsTr("video, müzik ve oyun sırasında kapanmaz"),
          "value": page.minutes(DisplaySettings.offMinutes) },
        { "id": "lock", "title": qsTr("Dönünce parola iste"), "hint": qsTr("koruyucudan ya da kapanan ekrandan sonra"),
          "on": DisplaySettings.lock },
        DisplaySettings.saver !== ""
            ? { "id": "preview", "title": qsTr("Koruyucuyu şimdi göster"), "action": qsTr("Göster") } : null
    ].filter((row) => row !== null)

    onChanged: (id, direction) => {
        switch (id) {
        case "brightness": DisplaySettings.setBrightness(DisplaySettings.brightness + direction * 5); break
        case "saver": {
            const at = Math.max(0, page.savers.findIndex((s) => s.id === DisplaySettings.saver))
            DisplaySettings.saver = page.savers[(at + direction + page.savers.length) % page.savers.length].id
            break
        }
        case "saverTime": DisplaySettings.saverMinutes = page.step(page.saverTimes, DisplaySettings.saverMinutes, direction); break
        case "off": DisplaySettings.offMinutes = page.step(page.offTimes, DisplaySettings.offMinutes, direction); break
        }
    }
    onActivated: (id) => {
        if (id === "lock") DisplaySettings.lock = !DisplaySettings.lock
        else if (id === "preview") DisplaySettings.preview()
    }
}
