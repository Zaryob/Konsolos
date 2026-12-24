import QtQuick

// What Katip can do on the home screen: find the screen for what the user wants.
QtObject {
    id: root

    property var apps: []          // entries of apps.json and installed apps
    property var crashed: ({})     // {id: true}

    // English, for the model. The titles on the tiles are translated, these are not.
    readonly property var hints: ({
        "terminal": ["Terminal", "command line"],
        "ssh": ["SSH", "connect to other computers"],
        "files": ["Files", "folders, copy, move, delete, USB drives"],
        "system": ["System", "processor, memory, temperature, processes, services, updates"],
        "network": ["Network", "Wi-Fi, Bluetooth, VPN, network tools"],
        "retro": ["Retro console", "old video games"],
        "media": ["Kadran", "music and video player"],
        "pins": ["Pins", "GPIO pins and I2C devices"],
        "store": ["Store", "install and remove apps"],
        "settings": ["Settings", "themes and colours, brightness, screen saver, when the screen goes off, volume"],
        "apps": ["Apps", "all installed apps"],
        "quick": ["Quick settings", "lock, screen off, log out, restart, power off"]
    })

    function aboutOf(id) {
        switch (id) {
        case "terminal": return qsTr("Komut satırı.")
        case "ssh": return qsTr("Başka bilgisayarlara bağlanmak için.")
        case "files": return qsTr("Klasörler, kopyalama, taşıma, silme ve USB bellekler.")
        case "system": return qsTr("İşlemci, bellek, sıcaklık, servisler ve güncellemeler.")
        case "network": return qsTr("Wi-Fi, Bluetooth, VPN ve ağ araçları.")
        case "retro": return qsTr("Eski konsolların oyunları.")
        case "media": return qsTr("Müzik ve video.")
        case "pins": return qsTr("GPIO pinleri ve I2C aygıtları.")
        case "store": return qsTr("Uygulama kurmak ve kaldırmak için.")
        case "settings": return qsTr("Tema, parlaklık, ekran koruyucu ve ses.")
        case "apps": return qsTr("Kurulu bütün uygulamalar.")
        case "quick": return qsTr("Kilitleme, ekranı kapatma, yeniden başlatma ve kapatma.")
        }
        return ""
    }

    function choiceOf(app) {
        const known = root.hints[app.id]
        const title = app.community ? app.title : qsTranslate("apps", app.title || "")
        return { "id": app.id, "title": title, "name": known ? known[0] : title,
                 "hint": known ? known[1] : (app.subtitle || "an installed app"),
                 "about": known ? root.aboutOf(app.id) : (app.storePackage ? app.subtitle : qsTr("Yüklediğiniz bir uygulama.")) }
    }

    readonly property var topic: {
        const fallen = root.apps.find((app) => root.crashed[app.id])
        return {
            "kind": "home", "action": "open", "title": qsTr("Ana ekran"), "screen": "Home screen",
            "greeting": fallen ? qsTr("%1 beklenmedik biçimde kapandı. Yeniden açabilir ya da ne yapmak istediğinizi yazabilirsiniz.")
                                     .arg(root.choiceOf(fallen).title)
                               : qsTr("Bir şey sorun ya da ne yapmak istediğinizi yazın; hangi ekranda yapıldığını bulayım."),
            "example": qsTr("ör. kulaklığımı bağlamak"),
            "choices": root.apps.map((app) => root.choiceOf(app))
                .concat([{ "id": "quick", "title": qsTr("Hızlı ayarlar"), "name": root.hints.quick[0],
                           "hint": root.hints.quick[1], "about": root.aboutOf("quick") }])
        }
    }
}
