#include <QtTest>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QSettings>
#include <QSize>
#include <QString>
#include <QTemporaryDir>
#include <QVariantList>

#include "terminalsettings.h"
#include "terminalthemes.h"

class SettingsTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void defaultsAndPersistence();
    void oldThemeIds();
    void themeData();
    void grid();

private:
    QString freshPath();

    QTemporaryDir m_dir;
    int m_counter = 0;
};

void SettingsTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
}

QString SettingsTest::freshPath()
{
    const QString path = m_dir.filePath(QStringLiteral("konsolos_%1.conf").arg(++m_counter));
    QFile::remove(path);
    qputenv("KONSOLOS_CONFIG", path.toLocal8Bit());
    return path;
}

void SettingsTest::defaultsAndPersistence()
{
    const QString path = freshPath();

    {
        TerminalSettings settings;
        QCOMPARE(settings.fontSize(), 13);
        QCOMPARE(settings.fontFamily(), QStringLiteral("JetBrains Mono"));
        QCOMPARE(settings.theme(), QStringLiteral("system"));
        QCOMPARE(settings.cursorStyle(), QStringLiteral("block"));
        QCOMPARE(settings.keybarMode(), QStringLiteral("auto"));

        settings.setFontSize(15);
        QCOMPARE(settings.fontSize(), 15);
    }

    {
        TerminalSettings settings;
        QCOMPARE(settings.fontSize(), 15);
    }

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString content = QString::fromUtf8(file.readAll());
    file.close();
    QVERIFY(content.contains(QStringLiteral("[terminal]")));
    QVERIFY(content.contains(QStringLiteral("fontSize=15")));

    {
        TerminalSettings settings;
        settings.setFontSize(30);
        QCOMPARE(settings.fontSize(), 17);

        settings.setTheme(QStringLiteral("yok"));
        QCOMPARE(settings.theme(), QStringLiteral("system"));

        settings.setKeybarMode(QStringLiteral("hide"));
        QCOMPARE(settings.keybarMode(), QStringLiteral("hide"));
    }

    {
        TerminalSettings settings;
        QCOMPARE(settings.fontSize(), 17);
        QCOMPARE(settings.keybarMode(), QStringLiteral("hide"));
    }
}

void SettingsTest::oldThemeIds()
{
    const QString path = freshPath();
    {
        QSettings old(path, QSettings::IniFormat);
        old.setValue(QStringLiteral("terminal/theme"), QStringLiteral("kehribar"));
    }
    TerminalSettings settings;
    QCOMPARE(settings.theme(), QStringLiteral("amber"));
}

void SettingsTest::themeData()
{
    freshPath();

    TerminalSettings settings;
    QCOMPARE(settings.lineHeightFor(13), 16);
    QCOMPARE(konsolosterm::terminalTheme(QStringLiteral("paper")).palette.bg, uint32_t(0xECE9E0));
    QCOMPARE(QString::fromLatin1(konsolosterm::terminalTheme(QStringLiteral("yok")).id),
             QStringLiteral("night"));
    QCOMPARE(settings.themes().size(), 7);
}

void SettingsTest::grid()
{
    freshPath();

    const QByteArray directory = qgetenv("KONSOLOS_TERM_FONT_DIR");
    if (!directory.isEmpty()) {
        const QDir fontDir(QString::fromLocal8Bit(directory));
        const QStringList files = fontDir.entryList({QStringLiteral("*.ttf")}, QDir::Files);
        for (const QString &file : files)
            QFontDatabase::addApplicationFont(fontDir.absoluteFilePath(file));
    }

    TerminalSettings settings;
    if (!settings.fontAvailable(QStringLiteral("JetBrains Mono")))
        QSKIP("JetBrains Mono not found");

    const QSize result = settings.gridFor(QStringLiteral("JetBrains Mono"), 13, 624, 348);
    QCOMPARE(result.width(), 80);
    QCOMPARE(result.height(), 21);
}

QTEST_MAIN(SettingsTest)
#include "settings_test.moc"
