#include "fileops.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#if defined(Q_OS_UNIX)
#include <unistd.h>
#endif

using namespace konsolosfiles;

namespace {

bool writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return file.write(data) == data.size();
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
}

bool runningAsRoot()
{
#if defined(Q_OS_UNIX)
    return ::geteuid() == 0;
#else
    return false;
#endif
}

} // namespace

class TstFileOps : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void copyFileKeepsContent();
    void copyIntoItselfFails();
    void copyIntoChildFails();
    void copyIntoItselfThroughLinkFails();
    void moveIntoSameFolderDoesNothing();
    void renameAndMkdirRunOnWorker();
    void crossDeviceMoveCopiesAndRemovesSource();
    void unreadableFolderKeepsSourceOnMove();
    void cancelRemovesPartialTarget();
    void closeFailureRemovesPartialTarget();

private:
    std::unique_ptr<QTemporaryDir> m_dir;
};

void TstFileOps::init()
{
    FileOps::setForceCopyPathForTests(false);
    FileOps::setSimulateCloseFailureForTests(false);
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
}

void TstFileOps::cleanup()
{
    FileOps::setForceCopyPathForTests(false);
    FileOps::setSimulateCloseFailureForTests(false);
    m_dir.reset();
}

void TstFileOps::copyFileKeepsContent()
{
    const QString src = m_dir->filePath(QStringLiteral("a.txt"));
    QVERIFY(writeFile(src, QByteArray("merhaba")));
    const QString dest = m_dir->filePath(QStringLiteral("hedef"));
    QVERIFY(QDir().mkpath(dest));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);
    ops.copy({src}, dest);
    QVERIFY(finished.wait(15000));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QCOMPARE(readFile(dest + QStringLiteral("/a.txt")), QByteArray("merhaba"));
}

void TstFileOps::copyIntoItselfFails()
{
    const QString src = m_dir->filePath(QStringLiteral("klasor"));
    QVERIFY(QDir().mkpath(src));
    QVERIFY(writeFile(src + QStringLiteral("/x.txt"), QByteArray("x")));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);
    ops.copy({src}, src);
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QCOMPARE(finished.at(0).at(1).toString(), QStringLiteral("Klasör kendi içine kopyalanamaz"));
    QVERIFY(QFileInfo::exists(src + QStringLiteral("/x.txt")));
    QVERIFY(!QFileInfo::exists(src + QStringLiteral("/klasor")));
}

void TstFileOps::copyIntoChildFails()
{
    const QString src = m_dir->filePath(QStringLiteral("ust"));
    QVERIFY(QDir().mkpath(src));
    const QString child = src + QStringLiteral("/alt");
    QVERIFY(QDir().mkpath(child));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);
    ops.copy({src}, child);
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QCOMPARE(finished.at(0).at(1).toString(), QStringLiteral("Klasör kendi içine kopyalanamaz"));
    QCOMPARE(QDir(child).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size(), 0);
}

void TstFileOps::copyIntoItselfThroughLinkFails()
{
    const QString src = m_dir->filePath(QStringLiteral("gercek"));
    QVERIFY(QDir().mkpath(src));
    const QString link = m_dir->filePath(QStringLiteral("bag"));
    QVERIFY(QFile::link(src, link));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);
    ops.copy({src}, link);
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QCOMPARE(finished.at(0).at(1).toString(), QStringLiteral("Klasör kendi içine kopyalanamaz"));
}

void TstFileOps::moveIntoSameFolderDoesNothing()
{
    const QString dir = m_dir->filePath(QStringLiteral("ayni"));
    QVERIFY(QDir().mkpath(dir));
    const QString file = dir + QStringLiteral("/belge.txt");
    QVERIFY(writeFile(file, QByteArray("veri")));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);
    ops.move({file}, dir);
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QVERIFY(QFileInfo::exists(file));
    QVERIFY(!QFileInfo::exists(dir + QStringLiteral("/belge (2).txt")));
}

void TstFileOps::renameAndMkdirRunOnWorker()
{
    const QString dir = m_dir->filePath(QStringLiteral("adlar"));
    QVERIFY(QDir().mkpath(dir));
    const QString file = dir + QStringLiteral("/eski.txt");
    QVERIFY(writeFile(file, QByteArray("veri")));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);

    QVERIFY(ops.rename(file, QStringLiteral("yeni.txt")));
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QVERIFY(QFileInfo::exists(dir + QStringLiteral("/yeni.txt")));
    QVERIFY(!QFileInfo::exists(file));

    finished.clear();
    QVERIFY(ops.mkdir(dir, QStringLiteral("alt")));
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QVERIFY(QFileInfo(dir + QStringLiteral("/alt")).isDir());
}

void TstFileOps::crossDeviceMoveCopiesAndRemovesSource()
{
    FileOps::setForceCopyPathForTests(true);

    const QString src = m_dir->filePath(QStringLiteral("kaynak"));
    QVERIFY(QDir().mkpath(src + QStringLiteral("/alt")));
    QVERIFY(writeFile(src + QStringLiteral("/a.txt"), QByteArray("aaaa")));
    QVERIFY(writeFile(src + QStringLiteral("/alt/b.txt"), QByteArray("bb")));
    QVERIFY(QFile::link(src + QStringLiteral("/a.txt"), src + QStringLiteral("/bag")));

    const QString dest = m_dir->filePath(QStringLiteral("hedef"));
    QVERIFY(QDir().mkpath(dest));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);
    ops.move({src}, dest);
    QVERIFY(finished.wait(20000));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QVERIFY(!QFileInfo::exists(src));
    QVERIFY(QFileInfo::exists(dest + QStringLiteral("/kaynak/a.txt")));
    QVERIFY(QFileInfo::exists(dest + QStringLiteral("/kaynak/alt/b.txt")));
    QVERIFY(QFileInfo(dest + QStringLiteral("/kaynak/bag")).isSymLink());
}

void TstFileOps::unreadableFolderKeepsSourceOnMove()
{
    if (runningAsRoot())
        QSKIP("root can read every folder");

    FileOps::setForceCopyPathForTests(true);

    const QString src = m_dir->filePath(QStringLiteral("kaynak"));
    QVERIFY(QDir().mkpath(src + QStringLiteral("/kapali")));
    QVERIFY(writeFile(src + QStringLiteral("/a.txt"), QByteArray("a")));
    QVERIFY(writeFile(src + QStringLiteral("/kapali/b.txt"), QByteArray("b")));
    const QString blocked = src + QStringLiteral("/kapali");
    QVERIFY(QFile::setPermissions(blocked, QFile::Permissions()));

    const QString dest = m_dir->filePath(QStringLiteral("hedef"));
    QVERIFY(QDir().mkpath(dest));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);
    ops.move({src}, dest);
    const bool got = finished.wait(20000);

    QFile::setPermissions(blocked,
                          QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    QVERIFY(got);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QVERIFY(QFileInfo::exists(src + QStringLiteral("/a.txt")));
    QVERIFY(!QFileInfo::exists(dest + QStringLiteral("/kaynak")));
}

void TstFileOps::cancelRemovesPartialTarget()
{
    const QString src = m_dir->filePath(QStringLiteral("buyuk.bin"));
    QFile file(src);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    // A sparse file: takes no space, but copying it lasts long enough to cancel.
    QVERIFY(file.resize(qint64(384) * 1024 * 1024));
    file.close();

    const QString dest = m_dir->filePath(QStringLiteral("hedef"));
    QVERIFY(QDir().mkpath(dest));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);
    bool cancelled = false;
    connect(&ops, &FileOps::progressChanged, this, [&ops, &cancelled]() {
        if (cancelled)
            return;
        cancelled = true;
        ops.cancel();
    }, Qt::DirectConnection);

    ops.copy({src}, dest);
    QVERIFY(finished.wait(30000));
    QCOMPARE(finished.count(), 1);
    QVERIFY(cancelled);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QVERIFY(!QFileInfo::exists(dest + QStringLiteral("/buyuk.bin")));
    QVERIFY(QFileInfo::exists(src));
}

void TstFileOps::closeFailureRemovesPartialTarget()
{
    FileOps::setSimulateCloseFailureForTests(true);

    const QString src = m_dir->filePath(QStringLiteral("veri.txt"));
    QVERIFY(writeFile(src, QByteArray("veri")));
    const QString dest = m_dir->filePath(QStringLiteral("hedef"));
    QVERIFY(QDir().mkpath(dest));

    FileOps ops;
    QSignalSpy finished(&ops, &FileOps::finished);
    ops.copy({src}, dest);
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QVERIFY(!QFileInfo::exists(dest + QStringLiteral("/veri.txt")));
    QVERIFY(QFileInfo::exists(src));
}

QTEST_GUILESS_MAIN(TstFileOps)
#include "tst_fileops.moc"
