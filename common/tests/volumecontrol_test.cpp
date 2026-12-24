// VolumeControl: reading wpctl's answer, and changing the volume through a stand-in wpctl.
#include "volumecontrol.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class VolumeControlTest : public QObject
{
    Q_OBJECT

private:
    static QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private slots:
    void parses()
    {
        int percent = -1;
        bool muted = true;
        QVERIFY(VolumeControl::parse(QStringLiteral("Volume: 0.35\n"), &percent, &muted));
        QCOMPARE(percent, 35);
        QVERIFY(!muted);
        QVERIFY(VolumeControl::parse(QStringLiteral("Volume: 1.00 [MUTED]\n"), &percent, &muted));
        QCOMPARE(percent, 100);
        QVERIFY(muted);
        QVERIFY(!VolumeControl::parse(QStringLiteral("Object '-1' not found\n"), &percent, &muted));
    }

    void changesTheVolume()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile script(dir.filePath(QStringLiteral("wpctl")));
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write("#!/bin/sh\ncd \"$(dirname \"$0\")\"\n"
                     "case $1 in\n"
                     "get-volume) echo \"Volume: $(cat level 2>/dev/null || echo 0.40)$(cat mute 2>/dev/null)\" ;;\n"
                     "set-volume) echo \"$3\" >> calls; sleep 0.05; n=${3%\\%*}; o=$(cat level 2>/dev/null || echo 0.40); o=${o#0.}; "
                     "case $3 in *+) n=$((${o#0} + n)) ;; *-) n=$((${o#0} - n)) ;; esac; "
                     "printf '%d.%02d' $((n / 100)) $((n % 100)) > level ;;\n"
                     "set-mute) if [ \"$3\" = 1 ]; then printf ' [MUTED]' > mute; else rm -f mute; fi ;;\n"
                     "esac\n");
        script.close();
        script.setPermissions(script.permissions() | QFileDevice::ExeOwner);
        qputenv("PATH", dir.path().toUtf8() + ':' + qgetenv("PATH"));

        VolumeControl volume;
        volume.setPercent(10);             // not known yet: nothing happens
        volume.refresh();
        QTRY_VERIFY(volume.available());
        QCOMPARE(volume.percent(), 40);

        for (int value = 45; value <= 80; value += 5)
            volume.setPercent(value);
        QCOMPARE(volume.percent(), 80);
        QTRY_COMPARE(read(dir.filePath(QStringLiteral("level"))), QByteArray("0.80"));
        // The first and the last value are set, those in between are skipped.
        QCOMPARE(read(dir.filePath(QStringLiteral("calls"))), QByteArray("45%\n80%\n"));

        // The keys start from what the sound server says, not from what is remembered here.
        QTest::qWait(200);
        QFile other(dir.filePath(QStringLiteral("level")));
        QVERIFY(other.open(QIODevice::WriteOnly | QIODevice::Truncate));
        other.write("0.50");
        other.close();
        volume.step(5);
        volume.step(5);
        volume.step(-20);
        QTRY_COMPARE(volume.percent(), 40);
        QCOMPARE(read(dir.filePath(QStringLiteral("calls"))), QByteArray("45%\n80%\n5%+\n15%-\n"));

        volume.setPercent(130);
        QCOMPARE(volume.percent(), 100);
        QTRY_COMPARE(read(dir.filePath(QStringLiteral("level"))), QByteArray("1.00"));

        QTest::qWait(200);
        volume.toggleMute();
        QVERIFY(volume.muted());
        QTRY_VERIFY(QFile::exists(dir.filePath(QStringLiteral("mute"))));
        QTest::qWait(200);
        QVERIFY(volume.muted());
        QCOMPARE(volume.percent(), 100);
    }

    void withoutWpctl()
    {
        qputenv("PATH", "/nonexistent");
        VolumeControl volume;
        volume.refresh();
        QTest::qWait(100);
        QVERIFY(!volume.available());
    }
};

QTEST_GUILESS_MAIN(VolumeControlTest)
#include "volumecontrol_test.moc"
