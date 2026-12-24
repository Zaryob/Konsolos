// DisplaySettings: what is kept over a restart, and values that are not usable.
#include "displaysettings.h"

#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class DisplaySettingsTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString path() const { return m_dir.filePath(QStringLiteral("k.conf")); }
    void write(const QByteArray &text)
    {
        QFile file(path());
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(text);
    }

private slots:
    void initTestCase() { qputenv("KONSOLOS_CONFIG", path().toUtf8()); }

    void defaults()
    {
        const DisplaySettings d;
        QCOMPARE(d.saver(), QStringLiteral("clock"));
        QCOMPARE(d.saverMinutes(), 5.0);
        QCOMPARE(d.offMinutes(), 0.0);
        QVERIFY(!d.lock());
    }

    void keeps()
    {
        write("[appearance]\ntheme=amber\n");
        {
            DisplaySettings d;
            QSignalSpy changed(&d, &DisplaySettings::changed);
            d.setSaver(QStringLiteral("rain"));
            d.setSaver(QStringLiteral("rain"));
            d.setSaver(QStringLiteral("no such thing"));
            d.setSaverMinutes(10);
            d.setSaverMinutes(-1);
            d.setOffMinutes(30);
            d.setLock(true);
            QCOMPARE(changed.size(), 4);
        }
        DisplaySettings d;
        QCOMPARE(d.saver(), QStringLiteral("rain"));
        QCOMPARE(d.saverMinutes(), 10.0);
        QCOMPARE(d.offMinutes(), 30.0);
        QVERIFY(d.lock());
        d.setSaver(QString());
        QVERIFY(DisplaySettings().saver().isEmpty());
        QCOMPARE(QSettings(path(), QSettings::IniFormat).value(QStringLiteral("appearance/theme")).toString(), QStringLiteral("amber"));
    }

    void written()
    {
        write("[ekran]\nkapanma_dk=3\n[display]\nsaver=fish\nsaver_after_minutes=-4\n");
        const DisplaySettings d;
        QVERIFY(d.saver().isEmpty());
        QCOMPARE(d.saverMinutes(), 0.0);
        QCOMPARE(d.offMinutes(), 3.0);
    }
};

QTEST_GUILESS_MAIN(DisplaySettingsTest)
#include "displaysettings_test.moc"
