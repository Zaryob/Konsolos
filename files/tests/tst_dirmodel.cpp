#include "dirmodel.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace konsolosfiles;

namespace {

bool writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return file.write(data) == data.size();
}

// Fake mountinfo: fuse.sshfs mount points.
bool writeMountInfo(const QString &path, const QStringList &mountPoints)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    QByteArray raw;
    int id = 100;
    for (const QString &point : mountPoints) {
        raw += QStringLiteral("%1 1 0:50 / %2 rw,nosuid,nodev - fuse.sshfs sshfs rw\n")
                   .arg(id++)
                   .arg(point)
                   .toUtf8();
    }
    return file.write(raw) == raw.size();
}

} // namespace

class TstDirModel : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void listsLocalFolder();
    void hiddenFilesAreListed();
    void marksAreKept();
    void folderWithMountListedAsynchronously();
    void sshfsMountEntryHasNoSizeOrDate();

private:
    std::unique_ptr<QTemporaryDir> m_dir;
};

void TstDirModel::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());

    // An empty list is used instead of the real mountinfo.
    const QString info = m_dir->filePath(QStringLiteral("mountinfo"));
    QVERIFY(writeMountInfo(info, QStringList()));
    qputenv("KONSOLOS_FILES_MOUNTINFO", info.toLocal8Bit());
}

void TstDirModel::cleanup()
{
    qunsetenv("KONSOLOS_FILES_MOUNTINFO");
    m_dir.reset();
}

void TstDirModel::listsLocalFolder()
{
    const QString dir = m_dir->filePath(QStringLiteral("liste"));
    QVERIFY(QDir().mkpath(dir));
    QVERIFY(writeFile(dir + QStringLiteral("/a.txt"), QByteArray("a")));
    QVERIFY(QDir().mkpath(dir + QStringLiteral("/alt")));

    DirModel model;
    model.setPath(dir);
    QVERIFY(!model.loading());
    QCOMPARE(model.count(), 3);
    QVERIFY(model.indexOfName(QStringLiteral("..")) >= 0);
    QVERIFY(model.indexOfName(QStringLiteral("a.txt")) >= 0);
    QVERIFY(model.indexOfName(QStringLiteral("alt")) >= 0);
}

void TstDirModel::hiddenFilesAreListed()
{
    const QString dir = m_dir->filePath(QStringLiteral("gizli"));
    QVERIFY(QDir().mkpath(dir));
    QVERIFY(writeFile(dir + QStringLiteral("/.gizli"), QByteArray("g")));

    DirModel model;
    model.setPath(dir);
    QCOMPARE(model.indexOfName(QStringLiteral(".gizli")), -1);

    model.setShowHidden(true);
    QVERIFY(model.indexOfName(QStringLiteral(".gizli")) >= 0);
}

void TstDirModel::marksAreKept()
{
    const QString dir = m_dir->filePath(QStringLiteral("isaret"));
    QVERIFY(QDir().mkpath(dir));
    QVERIFY(writeFile(dir + QStringLiteral("/a.txt"), QByteArray("a")));

    DirModel model;
    model.setPath(dir);
    const int row = model.indexOfName(QStringLiteral("a.txt"));
    QVERIFY(row >= 0);
    model.mark(row, true);
    QCOMPARE(model.markedCount(), 1);
    QCOMPARE(model.markedPaths(), QStringList{dir + QStringLiteral("/a.txt")});
}

void TstDirModel::folderWithMountListedAsynchronously()
{
    const QString root = m_dir->filePath(QStringLiteral("Ag"));
    QVERIFY(QDir().mkpath(root + QStringLiteral("/sunucu")));

    const QString info = m_dir->filePath(QStringLiteral("mountinfo2"));
    QVERIFY(writeMountInfo(info, {root + QStringLiteral("/sunucu")}));
    qputenv("KONSOLOS_FILES_MOUNTINFO", info.toLocal8Bit());

    DirModel model;
    model.setPath(root);
    QVERIFY(model.loading());

    QTRY_COMPARE_WITH_TIMEOUT(model.count(), 2, 10000);
    QVERIFY(!model.loading());
    QVERIFY(model.indexOfName(QStringLiteral("sunucu")) >= 0);
}

void TstDirModel::sshfsMountEntryHasNoSizeOrDate()
{
    const QString root = m_dir->filePath(QStringLiteral("Ag2"));
    QVERIFY(QDir().mkpath(root + QStringLiteral("/sunucu")));

    const QString info = m_dir->filePath(QStringLiteral("mountinfo3"));
    QVERIFY(writeMountInfo(info, {root + QStringLiteral("/sunucu")}));
    qputenv("KONSOLOS_FILES_MOUNTINFO", info.toLocal8Bit());

    DirModel model;
    model.setPath(root);
    QTRY_COMPARE_WITH_TIMEOUT(model.count(), 2, 10000);

    const int row = model.indexOfName(QStringLiteral("sunucu"));
    QVERIFY(row >= 0);
    const QModelIndex idx = model.index(row, 0);
    QCOMPARE(idx.data(DirModel::IsDirRole).toBool(), true);
    QVERIFY(!idx.data(DirModel::ModifiedRole).toDateTime().isValid());
    QVERIFY(idx.data(DirModel::PermissionsRole).toString().isEmpty());
    QCOMPARE(idx.data(DirModel::SizeTextRole).toString(), QStringLiteral("—"));
}

QTEST_GUILESS_MAIN(TstDirModel)
#include "tst_dirmodel.moc"
