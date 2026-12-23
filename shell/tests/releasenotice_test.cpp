// ReleaseNotice: every new version is told about once.
#include "releasenotice.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class ReleaseNoticeTest : public QObject
{
    Q_OBJECT

private:
    static void write(const QString &path, const QByteArray &text)
    {
        // As the script does it: written next to the file, then moved over it.
        QFile::remove(path + ".new");
        QFile file(path + ".new");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
        file.close();
        QFile::remove(path);
        QVERIFY(QFile::rename(path + ".new", path));
    }

private slots:
    void tellsOnce()
    {
        QTemporaryDir dir;
        const QString notice = dir.filePath("update");
        const QString seen = dir.filePath("state/seen");

        {
            ReleaseNotice first(notice, seen);
            QSignalSpy released(&first, &ReleaseNotice::released);
            QTest::qWait(50);
            QCOMPARE(released.count(), 0);
            QVERIFY(first.version().isEmpty());

            write(notice, "0.3.0\n");
            QTRY_COMPARE(released.count(), 1);
            QCOMPARE(released.at(0).at(0).toString(), QStringLiteral("0.3.0"));
        }

        // After a restart the version is still known, but not news.
        ReleaseNotice second(notice, seen);
        QSignalSpy again(&second, &ReleaseNotice::released);
        QTRY_COMPARE(second.version(), QStringLiteral("0.3.0"));
        QCOMPARE(again.count(), 0);

        write(notice, "0.4.0\n");
        QTRY_COMPARE(again.count(), 1);

        // Installed: the file goes away.
        QVERIFY(QFile::remove(notice));
        QTRY_VERIFY(second.version().isEmpty());
        QCOMPARE(again.count(), 1);
    }

    void ignoresOtherText()
    {
        QTemporaryDir dir;
        write(dir.filePath("update"), "<b>no</b>\n");
        ReleaseNotice notice(dir.filePath("update"), dir.filePath("seen"));
        QSignalSpy released(&notice, &ReleaseNotice::released);
        QTest::qWait(50);
        QCOMPARE(released.count(), 0);
        QVERIFY(notice.version().isEmpty());
    }
};

QTEST_GUILESS_MAIN(ReleaseNoticeTest)
#include "releasenotice_test.moc"
