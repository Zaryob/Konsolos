#include <QCoreApplication>

// This file only exists so that lupdate extracts the texts of apps.json,
// which lupdate cannot read. Keep it in sync with shell/data/apps.json.

namespace {

[[maybe_unused]] const char *const appsStrings[] = {
    QT_TRANSLATE_NOOP("apps", "Terminal"),
    //: Terminal kutusunun alt yazısı: kabuk (shell)
    QT_TRANSLATE_NOOP("apps", "kabuk"),
    QT_TRANSLATE_NOOP("apps", "SSH"),
    //: Dosya yolu, çevrilmemeli
    QT_TRANSLATE_NOOP("apps", "~/.ssh/config"),
    QT_TRANSLATE_NOOP("apps", "Dosyalar"),
    //: Dosyalar kutusunun alt yazısı: disk
    QT_TRANSLATE_NOOP("apps", "disk"),
    QT_TRANSLATE_NOOP("apps", "Sistem"),
    QT_TRANSLATE_NOOP("apps", "işlemler, sıcaklık"),
    QT_TRANSLATE_NOOP("apps", "Ağ"),
    //: Ağ kutusunun alt yazısı: ağ bağlantısı
    QT_TRANSLATE_NOOP("apps", "ağ"),
    QT_TRANSLATE_NOOP("apps", "Retro konsol"),
    //: Retro konsol kutusunun alt yazısı
    QT_TRANSLATE_NOOP("apps", "konsol moduna geç"),
    //: Name of the music and video player; keep it as is
    QT_TRANSLATE_NOOP("apps", "Kadran"),
    QT_TRANSLATE_NOOP("apps", "müzik"),
    QT_TRANSLATE_NOOP("apps", "Pinler"),
    QT_TRANSLATE_NOOP("apps", "gpio"),
    QT_TRANSLATE_NOOP("apps", "Uygulamalar"),
    QT_TRANSLATE_NOOP("apps", "topluluk"),
};

} // namespace
