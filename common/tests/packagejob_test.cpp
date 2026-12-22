#include <QTemporaryDir>
#include <QTest>
#include <QSignalSpy>

#include "packagejob.h"

using Phase = PackageProgress::Phase;

class PackageJobTest : public QObject
{
    Q_OBJECT

private slots:
    void progressLines()
    {
        QCOMPARE(parsePackageProgress(QString()).phase, Phase::None);

        const auto download = parsePackageProgress(QStringLiteral(
            "dlstatus:1:10:Retrieving file 1 of 2\ndlstatus:2:55.5:Retrieving file 2 of 2\n"));
        QCOMPARE(download.phase, Phase::Download);
        QCOMPARE(download.percent, 55.5);

        const auto install = parsePackageProgress(QStringLiteral(
            "dlstatus:2:100:Retrieving file 2 of 2\n"
            "pmstatus:libc6:arm64:40.25:Unpacking libc6\n"
            "pmerror:other:41:broken\n"));
        QCOMPARE(install.phase, Phase::Install);
        QCOMPARE(install.percent, 40.25);
        QCOMPARE(install.package, QStringLiteral("libc6"));

        // dpkg-exec is not a package.
        QVERIFY(parsePackageProgress(QStringLiteral("pmstatus:dpkg-exec:0:Running dpkg\n"))
                    .package.isEmpty());
        // The file may be read in the middle of a line.
        QCOMPARE(parsePackageProgress(QStringLiteral("dlstatus:1:30:File\ndlstatus:1:4")).percent, 30.0);
    }

    // The whole way with a stand-in for sudo that wants the password "demo".
    void passwordAndFinish()
    {
        QTemporaryDir dir;
        QFile sudo(dir.filePath(QStringLiteral("sudo")));
        QVERIFY(sudo.open(QIODevice::WriteOnly));
        sudo.write("#!/bin/sh\n"
                   "if [ \"$1\" = -n ]; then echo 'sudo: a password is required' >&2; exit 1; fi\n"
                   "read -r p; [ \"$p\" = demo ] || { echo 'sudo: 1 incorrect password attempt' >&2; exit 1; }\n"
                   "shift 5; echo \"$*\" > \"$KONSOLOS_PACKAGE_STATE/args\"\n"
                   "echo 'done install htop' > \"$KONSOLOS_PACKAGE_STATE/state\"\n");
        sudo.close();
        sudo.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("PATH", dir.path().toUtf8() + ':' + qgetenv("PATH"));
        qputenv("KONSOLOS_PACKAGE_STATE", dir.path().toUtf8());
        qputenv("KONSOLOS_PACKAGE_HELPER", "/helper");

        PackageJob job;
        QSignalSpy finished(&job, &PackageJob::finished);
        QVERIFY(job.run(QStringLiteral("install"), QStringLiteral("htop")));
        QVERIFY(!job.run(QStringLiteral("check")));    // one at a time
        QTRY_COMPARE(job.state(), PackageJob::Password);
        QVERIFY(job.error().isEmpty());

        job.submitPassword(QStringLiteral("wrong"));
        QTRY_COMPARE(job.state(), PackageJob::Password);
        QVERIFY(!job.error().isEmpty());

        job.submitPassword(QStringLiteral("demo"));
        QTRY_COMPARE(job.state(), PackageJob::Done);
        QCOMPARE(finished.size(), 1);
        QCOMPARE(finished.first().at(2).toBool(), true);
        QFile args(dir.filePath(QStringLiteral("args")));
        QVERIFY(args.open(QIODevice::ReadOnly));
        QCOMPARE(args.readAll().trimmed(), QByteArray("/helper start install htop"));
    }
};

QTEST_GUILESS_MAIN(PackageJobTest)
#include "packagejob_test.moc"
