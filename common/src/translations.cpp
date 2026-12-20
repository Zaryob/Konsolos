#include "translations.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>
#include <cstdio>

namespace {

void report(const QString &line)
{
    std::fprintf(stderr, "pt35: %s\n", qPrintable(line));
}

} // namespace

void installTranslations(QCoreApplication *app)
{
    if (!app)
        return;

    const QString requested = qEnvironmentVariable("PT35_LANG").trimmed();
    const bool debug = !requested.isEmpty();
    const QLocale locale = debug ? QLocale(requested) : QLocale::system();

    // Dates and numbers follow the UI language, in C++ and in QML (Qt.locale()).
    QLocale::setDefault(locale);

    // Source language: nothing to load.
    if (locale.language() == QLocale::Turkish)
        return;

    // Qt's own strings first; the application translator is queried first
    // because translators are searched in reverse installation order.
    const QString qtDir = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    auto *qtTranslator = new QTranslator(app);
    if (qtTranslator->load(locale, QStringLiteral("qtbase"), QStringLiteral("_"), qtDir)) {
        app->installTranslator(qtTranslator);
        if (debug)
            report(QStringLiteral("Qt çevirisi yüklendi: %1").arg(qtTranslator->filePath()));
    } else {
        delete qtTranslator;
    }

    auto *appTranslator = new QTranslator(app);
    if (appTranslator->load(locale, QStringLiteral("konsolos"), QStringLiteral("_"),
                            QStringLiteral(":/i18n"))) {
        app->installTranslator(appTranslator);
        if (debug)
            report(QStringLiteral("çeviri yüklendi: %1").arg(appTranslator->filePath()));
    } else {
        delete appTranslator;
        if (debug)
            report(QStringLiteral("çeviri bulunamadı: %1").arg(locale.name()));
    }
}
