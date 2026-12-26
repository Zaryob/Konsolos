#include <QCoreApplication>

// This file only exists so that lupdate extracts the texts of apps.json,
// which lupdate cannot read. Keep it in sync with shell/data/apps.json.

namespace {

[[maybe_unused]] const char *const appsStrings[] = {
    QT_TRANSLATE_NOOP("apps", "Terminal"),
    //: Subtitle of the Terminal tile: shell
    QT_TRANSLATE_NOOP("apps", "kabuk"),
    QT_TRANSLATE_NOOP("apps", "SSH"),
    //: A file path, not to be translated
    QT_TRANSLATE_NOOP("apps", "~/.ssh/config"),
    QT_TRANSLATE_NOOP("apps", "Dosyalar"),
    //: Subtitle of the Files tile: disk
    QT_TRANSLATE_NOOP("apps", "disk"),
    QT_TRANSLATE_NOOP("apps", "Sistem"),
    QT_TRANSLATE_NOOP("apps", "işlemler, sıcaklık"),
    QT_TRANSLATE_NOOP("apps", "Ağ"),
    //: Subtitle of the Network tile: network connection
    QT_TRANSLATE_NOOP("apps", "ağ"),
    QT_TRANSLATE_NOOP("apps", "Retro konsol"),
    //: Subtitle of the Retro console tile
    QT_TRANSLATE_NOOP("apps", "konsol modu"),
    //: Name of the music and video player
    QT_TRANSLATE_NOOP("apps", "Müzik"),
    //: Subtitle of the Music tile
    QT_TRANSLATE_NOOP("apps", "radyo, podcast"),
    QT_TRANSLATE_NOOP("apps", "Pinler"),
    QT_TRANSLATE_NOOP("apps", "gpio"),
    QT_TRANSLATE_NOOP("apps", "Mağaza"),
    QT_TRANSLATE_NOOP("apps", "uygulama kur"),
    QT_TRANSLATE_NOOP("apps", "Ayarlar"),
    QT_TRANSLATE_NOOP("apps", "ekran, ses, tema"),
    QT_TRANSLATE_NOOP("apps", "Uygulamalar"),
    QT_TRANSLATE_NOOP("apps", "topluluk"),
};

} // namespace
