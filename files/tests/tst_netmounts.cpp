#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "fileops.h"
#include "netmounts.h"

using namespace konsolosfiles;

namespace {

bool writeBytes(const QString &path, const QByteArray &data, QFile::Permissions perms)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(data);
    file.close();
    return QFile::setPermissions(path, perms);
}

QByteArray readBytes(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
}

} // namespace

class TstNetMounts : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void aliasValidation();
    void octalEscapes();
    void mountFolderName();
    void mountFlow();
    void mountRefusedWhenNotEmpty();
    void errorMapping_data();
    void errorMapping();
    void unmountFlow();
    void removePermanentlyKeepsSymlinkTarget();
    void removePermanentlyRefusesOutsideMount();
    void removePermanentlyRefusesSymlinkEscape();

private:
    QString mountRoot() const { return m_home + QStringLiteral("/Network"); }
    QString serverMount(const QString &alias) const
    {
        return mountRoot() + QLatin1Char('/') + alias;
    }

    void writeMountInfo(const QStringList &lines);
    void writeScript(const QString &name, const QString &body);
    QString mountInfoLine(const QString &point) const;

    QTemporaryDir m_dir;
    QString m_home;
    QString m_bin;
    QString m_mountInfo;
    QString m_log;
};

void TstNetMounts::mountFolderName()
{
    QTemporaryDir home;
    QVERIFY(home.isValid());
    QCOMPARE(NetMounts(home.path(), m_mountInfo).rootPath(), home.filePath(QStringLiteral("Network")));
    // The folder's earlier name stays in use where it exists.
    QVERIFY(QDir(home.path()).mkpath(QStringLiteral("Ağ")));
    QCOMPARE(NetMounts(home.path(), m_mountInfo).rootPath(), home.filePath(QStringLiteral("Ağ")));
}

void TstNetMounts::initTestCase()
{
    QVERIFY(m_dir.isValid());

    m_home = m_dir.filePath(QStringLiteral("home"));
    m_bin = m_dir.filePath(QStringLiteral("bin"));
    m_log = m_dir.filePath(QStringLiteral("tool.log"));
    m_mountInfo = m_dir.filePath(QStringLiteral("mountinfo"));

    QVERIFY(QDir().mkpath(m_home + QStringLiteral("/.ssh")));
    QVERIFY(QDir().mkpath(mountRoot()));
    QVERIFY(QDir().mkpath(m_bin));
    QVERIFY(QDir().mkpath(m_dir.filePath(QStringLiteral("config"))));

    qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("config"))));
    qputenv("PATH", QFile::encodeName(m_bin));
    qputenv("KONSOLOS_FILES_MOUNTINFO", QFile::encodeName(m_mountInfo));

    QVERIFY(writeBytes(m_mountInfo, QByteArray(), QFile::ReadOwner | QFile::WriteOwner));
    QVERIFY(writeBytes(m_home + QStringLiteral("/.ssh/config"),
                       QByteArray("Host srv\n"
                                  "    HostName sunucu.example\n"
                                  "    User ali\n"
                                  "    Port 2222\n"),
                       QFile::ReadOwner | QFile::WriteOwner));
}

void TstNetMounts::cleanup()
{
    QDir(mountRoot()).removeRecursively();
    QDir().mkpath(mountRoot());
    QFile::remove(m_log);
    writeMountInfo({});
}

void TstNetMounts::writeMountInfo(const QStringList &lines)
{
    QByteArray data;
    for (const QString &line : lines) {
        data += line.toUtf8();
        data += '\n';
    }
    QVERIFY(writeBytes(m_mountInfo, data, QFile::ReadOwner | QFile::WriteOwner));
}

void TstNetMounts::writeScript(const QString &name, const QString &body)
{
    const QString path = m_bin + QLatin1Char('/') + name;
    QVERIFY(writeBytes(path, body.toUtf8(),
                       QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                           | QFile::ReadGroup | QFile::ExeGroup
                           | QFile::ReadOther | QFile::ExeOther));
}

QString TstNetMounts::mountInfoLine(const QString &point) const
{
    return QStringLiteral("36 35 0:32 / %1 rw,nosuid,nodev shared:1 - fuse.sshfs sshfs rw")
        .arg(point);
}

void TstNetMounts::aliasValidation()
{
    QVERIFY(NetMounts::isValidAlias(QStringLiteral("srv")));
    QVERIFY(NetMounts::isValidAlias(QStringLiteral("srv-1.example_2")));
    QVERIFY(NetMounts::isValidAlias(QStringLiteral(".gizli")));

    QVERIFY(!NetMounts::isValidAlias(QString()));
    QVERIFY(!NetMounts::isValidAlias(QStringLiteral(".")));
    QVERIFY(!NetMounts::isValidAlias(QStringLiteral("..")));
    QVERIFY(!NetMounts::isValidAlias(QStringLiteral("-x")));
    QVERIFY(!NetMounts::isValidAlias(QStringLiteral("a b")));
    QVERIFY(!NetMounts::isValidAlias(QStringLiteral("a/b")));
    QVERIFY(!NetMounts::isValidAlias(QStringLiteral("a:b")));
    QVERIFY(!NetMounts::isValidAlias(QStringLiteral("a*")));
    QVERIFY(!NetMounts::isValidAlias(QStringLiteral("ş")));
}

void TstNetMounts::octalEscapes()
{
    QCOMPARE(NetMounts::decodeMountField(QStringLiteral("a\\040b")), QStringLiteral("a b"));
    QCOMPARE(NetMounts::decodeMountField(QStringLiteral("a\\011b")), QStringLiteral("a\tb"));
    QCOMPARE(NetMounts::decodeMountField(QStringLiteral("a\\012b")), QStringLiteral("a\nb"));
    QCOMPARE(NetMounts::decodeMountField(QStringLiteral("a\\134b")), QStringLiteral("a\\b"));
    QCOMPARE(NetMounts::decodeMountField(QStringLiteral("a\\04b")), QStringLiteral("a\\04b"));
    QCOMPARE(NetMounts::decodeMountField(QStringLiteral("d\\252z")),
             QStringLiteral("d") + QChar(0xAA) + QStringLiteral("z"));

    writeMountInfo({
        QStringLiteral("20 1 8:1 / / rw shared:1 - ext4 /dev/sda1 rw"),
        QStringLiteral("21 1 0:33 / /media/disk rw shared:2 - fuse.sshfs sshfs rw"),
        QStringLiteral("36 35 0:32 / /home/u/Ağ/uzak\\040sunucu rw shared:1 - fuse.sshfs sshfs rw"),
    });

    const QStringList mounts = NetMounts::sshfsMountPoints(m_mountInfo);
    QCOMPARE(mounts.size(), 2);
    QCOMPARE(mounts.value(0), QStringLiteral("/media/disk"));
    QCOMPARE(mounts.value(1), QStringLiteral("/home/u/Ağ/uzak sunucu"));

    QVERIFY(NetMounts::isUnderMount(QStringLiteral("/media/disk"), mounts));
    QVERIFY(NetMounts::isUnderMount(QStringLiteral("/media/disk/alt"), mounts));
    QVERIFY(!NetMounts::isUnderMount(QStringLiteral("/media/diskx"), mounts));
    QVERIFY(!NetMounts::isUnderMount(QStringLiteral("/"), mounts));
}

void TstNetMounts::mountFlow()
{
    writeScript(QStringLiteral("sshfs"),
                QStringLiteral("#!/bin/sh\nprintf '%s\\n' \"$@\" > %1\nexit 0\n").arg(m_log));
    writeScript(QStringLiteral("fusermount3"), QStringLiteral("#!/bin/sh\nexit 0\n"));

    NetMounts net(m_home, m_mountInfo);
    QVERIFY(net.available());
    QCOMPARE(net.count(), 1);

    const QVariantMap server = net.servers().value(0).toMap();
    QCOMPARE(server.value(QStringLiteral("alias")).toString(), QStringLiteral("srv"));
    QCOMPARE(server.value(QStringLiteral("address")).toString(), QStringLiteral("ali@sunucu.example:2222"));
    QCOMPARE(server.value(QStringLiteral("mountPoint")).toString(), serverMount(QStringLiteral("srv")));
    QCOMPARE(server.value(QStringLiteral("mounted")).toBool(), false);
    QCOMPARE(server.value(QStringLiteral("canMount")).toBool(), true);

    QSignalSpy spy(&net, &NetMounts::mountFinished);
    net.mount(QStringLiteral("srv"));
    QVERIFY(!spy.isEmpty() || spy.wait(5000));
    QCOMPARE(spy.count(), 1);

    const QList<QVariant> args = spy.takeFirst();
    QCOMPARE(args.at(0).toString(), QStringLiteral("srv"));
    QCOMPARE(args.at(1).toBool(), true);
    QCOMPARE(args.at(2).toString(), serverMount(QStringLiteral("srv")));
    QVERIFY(!args.at(3).toString().isEmpty());

    const QStringList logged =
        QString::fromUtf8(readBytes(m_log)).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QVERIFY(logged.contains(QStringLiteral("-o")));
    QVERIFY(logged.contains(QStringLiteral("--")));
    QVERIFY(logged.contains(QStringLiteral("srv:")));
    QVERIFY(logged.contains(serverMount(QStringLiteral("srv"))));
    for (const QString &arg : logged) {
        if (arg.contains(QLatin1String("BatchMode"))
            || arg.contains(QLatin1String("StrictHostKeyChecking")))
            return;
    }
    QFAIL("sshfs seçenekleri komut satırında yok");
}

void TstNetMounts::mountRefusedWhenNotEmpty()
{
    writeScript(QStringLiteral("sshfs"),
                QStringLiteral("#!/bin/sh\nprintf '%s\\n' \"$@\" > %1\nexit 0\n").arg(m_log));
    writeScript(QStringLiteral("fusermount3"), QStringLiteral("#!/bin/sh\nexit 0\n"));

    const QString point = serverMount(QStringLiteral("srv"));
    QVERIFY(QDir().mkpath(point));
    QVERIFY(writeBytes(point + QStringLiteral("/keep.txt"), QByteArray("x"),
                       QFile::ReadOwner | QFile::WriteOwner));

    NetMounts net(m_home, m_mountInfo);
    QSignalSpy spy(&net, &NetMounts::mountFinished);
    net.mount(QStringLiteral("srv"));
    QVERIFY(!spy.isEmpty() || spy.wait(5000));

    const QList<QVariant> args = spy.takeFirst();
    QCOMPARE(args.at(1).toBool(), false);
    QCOMPARE(args.at(3).toString(),
             QCoreApplication::translate("NetMounts", "Klasör boş değil"));
    QVERIFY(!QFile::exists(m_log));
}

void TstNetMounts::errorMapping_data()
{
    QTest::addColumn<QString>("stderrText");
    QTest::addColumn<QString>("expected");

    QTest::newRow("permission")
        << QStringLiteral("Permission denied (publickey).\n")
        << QCoreApplication::translate("NetMounts",
                                       "Anahtarla giriş gerekli: önce SSH'dan bağlanıp anahtar kurun");
    QTest::newRow("hostkey")
        << QStringLiteral("Host key verification failed.\n")
        << QCoreApplication::translate("NetMounts",
                                       "Sunucu tanınmıyor: önce SSH uygulamasından bir kez bağlanın");
    QTest::newRow("timeout")
        << QStringLiteral("ssh: connect to host sunucu.example port 2222: Connection timed out\n")
        << QCoreApplication::translate("NetMounts", "Sunucuya ulaşılamıyor");
    QTest::newRow("unreachable")
        << QStringLiteral("ssh: connect to host sunucu.example port 2222: No route to host\n")
        << QCoreApplication::translate("NetMounts", "Sunucuya ulaşılamıyor");
    QTest::newRow("other")
        << QStringLiteral("bazı gürültü\nfuse: bad mount point\n")
        << QStringLiteral("fuse: bad mount point");
}

void TstNetMounts::errorMapping()
{
    QFETCH(QString, stderrText);
    QFETCH(QString, expected);

    const QString dataFile = m_dir.filePath(QStringLiteral("stderr.txt"));
    QVERIFY(writeBytes(dataFile, stderrText.toUtf8(), QFile::ReadOwner | QFile::WriteOwner));
    writeScript(QStringLiteral("sshfs"),
                QStringLiteral("#!/bin/sh\n/bin/cat '%1' >&2\nexit 1\n").arg(dataFile));
    writeScript(QStringLiteral("fusermount3"), QStringLiteral("#!/bin/sh\nexit 0\n"));

    NetMounts net(m_home, m_mountInfo);
    QSignalSpy spy(&net, &NetMounts::mountFinished);
    net.mount(QStringLiteral("srv"));
    QVERIFY(!spy.isEmpty() || spy.wait(5000));

    const QList<QVariant> args = spy.takeFirst();
    QCOMPARE(args.at(1).toBool(), false);
    QCOMPARE(args.at(3).toString(), expected);
}

void TstNetMounts::unmountFlow()
{
    writeScript(QStringLiteral("sshfs"), QStringLiteral("#!/bin/sh\nexit 0\n"));
    writeScript(QStringLiteral("fusermount3"),
                QStringLiteral("#!/bin/sh\nprintf '%s\\n' \"$@\" > %1\nexit 0\n").arg(m_log));

    const QString point = serverMount(QStringLiteral("srv"));
    QVERIFY(QDir().mkpath(point));
    writeMountInfo({mountInfoLine(point)});

    NetMounts net(m_home, m_mountInfo);
    QCOMPARE(net.count(), 1);
    QCOMPARE(net.servers().value(0).toMap().value(QStringLiteral("mounted")).toBool(), true);
    QVERIFY(net.isNetworkPath(point));
    QVERIFY(net.isNetworkPath(point + QStringLiteral("/alt/klasör")));
    QVERIFY(!net.isNetworkPath(m_home));

    QSignalSpy spy(&net, &NetMounts::unmountFinished);
    net.unmount(QStringLiteral("srv"));
    QVERIFY(!spy.isEmpty() || spy.wait(5000));

    const QList<QVariant> args = spy.takeFirst();
    QCOMPARE(args.at(0).toString(), QStringLiteral("srv"));
    QCOMPARE(args.at(1).toBool(), true);

    const QStringList logged =
        QString::fromUtf8(readBytes(m_log)).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QCOMPARE(logged.value(0), QStringLiteral("-u"));
    QCOMPARE(logged.value(1), QStringLiteral("--"));
    QCOMPARE(logged.value(2), point);

    QVERIFY(!QFile::exists(point));
}

void TstNetMounts::removePermanentlyKeepsSymlinkTarget()
{
    const QString point = serverMount(QStringLiteral("srv"));
    const QString tree = point + QStringLiteral("/agac");
    QVERIFY(QDir().mkpath(tree + QStringLiteral("/alt")));
    QVERIFY(writeBytes(tree + QStringLiteral("/dosya.txt"), QByteArray("veri"),
                       QFile::ReadOwner | QFile::WriteOwner));
    QVERIFY(writeBytes(tree + QStringLiteral("/alt/ic.txt"), QByteArray("veri"),
                       QFile::ReadOwner | QFile::WriteOwner));

    const QString outside = m_dir.filePath(QStringLiteral("disari"));
    QVERIFY(QDir().mkpath(outside));
    QVERIFY(writeBytes(outside + QStringLiteral("/koru.txt"), QByteArray("koru"),
                       QFile::ReadOwner | QFile::WriteOwner));

    QVERIFY(QFile::link(outside, tree + QStringLiteral("/baglanti")));
    writeMountInfo({mountInfoLine(point)});

    FileOps ops;
    QSignalSpy spy(&ops, &FileOps::finished);
    ops.removePermanently({tree});
    QVERIFY(!spy.isEmpty() || spy.wait(10000));

    const QList<QVariant> args = spy.takeFirst();
    QVERIFY2(args.at(0).toBool(), qPrintable(args.at(1).toString()));

    QVERIFY(!QFile::exists(tree));
    QVERIFY(QFile::exists(outside + QStringLiteral("/koru.txt")));
    QVERIFY(QFile::exists(point));
}

void TstNetMounts::removePermanentlyRefusesOutsideMount()
{
    const QString point = serverMount(QStringLiteral("srv"));
    QVERIFY(QDir().mkpath(point));
    writeMountInfo({mountInfoLine(point)});

    const QString outside = m_dir.filePath(QStringLiteral("gizli"));
    QVERIFY(QDir().mkpath(outside));
    QVERIFY(writeBytes(outside + QStringLiteral("/koru.txt"), QByteArray("koru"),
                       QFile::ReadOwner | QFile::WriteOwner));

    FileOps ops;
    QSignalSpy spy(&ops, &FileOps::finished);
    ops.removePermanently({outside + QStringLiteral("/koru.txt")});
    QVERIFY(!spy.isEmpty() || spy.wait(10000));

    const QList<QVariant> args = spy.takeFirst();
    QCOMPARE(args.at(0).toBool(), false);
    QVERIFY(QFile::exists(outside + QStringLiteral("/koru.txt")));
}

void TstNetMounts::removePermanentlyRefusesSymlinkEscape()
{
    const QString point = serverMount(QStringLiteral("srv"));
    QVERIFY(QDir().mkpath(point));
    writeMountInfo({mountInfoLine(point)});

    // Bağlama noktası içindeki bağlantı yerel bir klasöre işaret eder.
    const QString outside = m_dir.filePath(QStringLiteral("kacis"));
    QVERIFY(QDir().mkpath(outside));
    QVERIFY(writeBytes(outside + QStringLiteral("/koru.txt"), QByteArray("koru"),
                       QFile::ReadOwner | QFile::WriteOwner));

    const QString link = point + QStringLiteral("/baglanti");
    QVERIFY(QFile::link(outside, link));

    {
        const QString escaped = link + QStringLiteral("/koru.txt");
        FileOps ops;
        QSignalSpy spy(&ops, &FileOps::finished);
        ops.removePermanently({escaped});
        QVERIFY(!spy.isEmpty() || spy.wait(10000));

        const QList<QVariant> args = spy.takeFirst();
        QCOMPARE(args.at(0).toBool(), false);
        QCOMPARE(args.at(1).toString(),
                 QCoreApplication::translate("FileOps",
                                             "Öğe ağ klasörünün dışında, silinmedi: %1")
                     .arg(escaped));
        QVERIFY(QFile::exists(outside + QStringLiteral("/koru.txt")));
        QVERIFY(QFileInfo(link).isSymLink());
    }

    // Bağlantının kendisi yalnızca bağlantı olarak silinir.
    {
        FileOps ops;
        QSignalSpy spy(&ops, &FileOps::finished);
        ops.removePermanently({link});
        QVERIFY(!spy.isEmpty() || spy.wait(10000));

        const QList<QVariant> args = spy.takeFirst();
        QVERIFY2(args.at(0).toBool(), qPrintable(args.at(1).toString()));
        QVERIFY(!QFileInfo(link).isSymLink());
        QVERIFY(!QFileInfo::exists(link));
        QVERIFY(QDir(outside).exists());
        QVERIFY(QFile::exists(outside + QStringLiteral("/koru.txt")));
        QVERIFY(QFile::exists(point));
    }
}

QTEST_GUILESS_MAIN(TstNetMounts)

#include "tst_netmounts.moc"
