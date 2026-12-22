// The interface language: Turkish is the source, every other language without a
// catalogue of its own falls back to English.
#include "translations.h"

#include <QCoreApplication>
#include <QLocale>
#include <QTest>

class TranslationsTest : public QObject
{
    Q_OBJECT

private slots:
    void fallback_data()
    {
        QTest::addColumn<QByteArray>("requested");
        QTest::addColumn<QString>("files");
        QTest::addColumn<QLocale::Language>("language");
        // Installed translators stay for the life of the process, so Turkish comes first.
        QTest::newRow("tr") << QByteArray("tr") << QStringLiteral("Dosyalar") << QLocale::Turkish;
        QTest::newRow("de") << QByteArray("de_DE") << QStringLiteral("Files") << QLocale::English;
        QTest::newRow("C") << QByteArray("C") << QStringLiteral("Files") << QLocale::English;
        QTest::newRow("en") << QByteArray("en_GB") << QStringLiteral("Files") << QLocale::English;
    }

    void fallback()
    {
        QFETCH(QByteArray, requested);
        QFETCH(QString, files);
        QFETCH(QLocale::Language, language);
        qputenv("KONSOLOS_LANG", requested);
        installTranslations(QCoreApplication::instance());
        QCOMPARE(QCoreApplication::translate("apps", "Dosyalar"), files);
        QCOMPARE(QLocale().language(), language);
    }
};

QTEST_GUILESS_MAIN(TranslationsTest)
#include "translations_test.moc"
