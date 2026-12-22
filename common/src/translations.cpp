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

QTranslator *loadCatalogue(const QLocale &locale, QObject *parent)
{
    auto *translator = new QTranslator(parent);
    if (translator->load(locale, QStringLiteral("konsolos"), QStringLiteral("_"),
                         QStringLiteral(":/i18n"))
        && !translator->isEmpty())
        return translator;
    delete translator;
    return nullptr;
}

} // namespace

void installTranslations(QCoreApplication *app)
{
    if (!app)
        return;

    const QString requested = qEnvironmentVariable("KONSOLOS_LANG").trimmed();
    const bool debug = !requested.isEmpty();
    QLocale locale = debug ? QLocale(requested) : QLocale::system();

    // Turkish is the source language of the strings: nothing to load.
    if (locale.language() == QLocale::Turkish) {
        QLocale::setDefault(locale);
        return;
    }

    // Any language without a catalogue gets English, dates and numbers included.
    QTranslator *appTranslator = loadCatalogue(locale, app);
    if (!appTranslator) {
        if (debug)
            report(QStringLiteral("no translation for %1, using English").arg(locale.name()));
        locale = QLocale(QLocale::English);
        appTranslator = loadCatalogue(locale, app);
    }
    if (!appTranslator) {
        report(QStringLiteral("the English catalogue is missing from this build"));
        QLocale::setDefault(QLocale(QLocale::Turkish, QLocale::Turkey));
        return;
    }

    // Dates and numbers follow the language of the interface (C++ and QML's Qt.locale()).
    QLocale::setDefault(locale);

    // Qt's own strings first; the app's translator goes last, because translators are
    // searched in reverse order.
    const QString qtDir = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    auto *qtTranslator = new QTranslator(app);
    if (qtTranslator->load(locale, QStringLiteral("qtbase"), QStringLiteral("_"), qtDir))
        app->installTranslator(qtTranslator);
    else
        delete qtTranslator;

    if (debug)
        report(QStringLiteral("translation loaded: %1").arg(appTranslator->filePath()));
    app->installTranslator(appTranslator);
}
