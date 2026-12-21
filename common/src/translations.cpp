#include "translations.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>
#include <cstdio>

namespace {

void report(const QString &line)
{
    std::fprintf(stderr, "konsolos: %s\n", qPrintable(line));
}

// Arayüz Türkçe kaldığında tarih ve sayılar da Türkçe olmalı.
void setTurkishDefault()
{
    QLocale::setDefault(QLocale(QLocale::Turkish, QLocale::Turkey));
}

} // namespace

void installTranslations(QCoreApplication *app)
{
    if (!app)
        return;

    const QString requested = qEnvironmentVariable("KONSOLOS_LANG").trimmed();
    const bool debug = !requested.isEmpty();
    const QLocale locale = debug ? QLocale(requested) : QLocale::system();

    // Kaynak dil: yüklenecek bir şey yok.
    if (locale.language() == QLocale::Turkish) {
        QLocale::setDefault(locale);
        return;
    }

    // Arayüzün gerçekten hangi dilde olacağını uygulama kataloğu belirler.
    auto *appTranslator = new QTranslator(app);
    if (!appTranslator->load(locale, QStringLiteral("konsolos"), QStringLiteral("_"),
                             QStringLiteral(":/i18n"))) {
        delete appTranslator;
        setTurkishDefault();
        if (debug) {
            report(QStringLiteral("çeviri bulunamadı: %1").arg(locale.name()));
            report(QStringLiteral("arayüz Türkçe kaldı, yerel ayar Türkçe"));
        }
        return;
    }

    const QString appFile = appTranslator->filePath();
    if (appTranslator->isEmpty()) {
        delete appTranslator;
        setTurkishDefault();
        if (debug) {
            report(QStringLiteral("çeviri kataloğu boş: %1").arg(appFile));
            report(QStringLiteral("arayüz Türkçe kaldı, yerel ayar Türkçe"));
        }
        return;
    }

    // Tarih ve sayılar arayüz diliyle aynı olsun (C++ ve QML Qt.locale()).
    QLocale::setDefault(locale);

    // Önce Qt'nin kendi dizeleri; uygulama çevirisi en son kurulur,
    // çeviriciler tersten arandığı için ilk sırada gelir.
    const QString qtDir = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    auto *qtTranslator = new QTranslator(app);
    if (qtTranslator->load(locale, QStringLiteral("qtbase"), QStringLiteral("_"), qtDir)) {
        app->installTranslator(qtTranslator);
        if (debug)
            report(QStringLiteral("Qt çevirisi yüklendi: %1").arg(qtTranslator->filePath()));
    } else {
        delete qtTranslator;
    }

    app->installTranslator(appTranslator);
    if (debug)
        report(QStringLiteral("çeviri yüklendi: %1").arg(appFile));
}
