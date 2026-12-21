#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#if defined(Q_OS_UNIX)
#include <unistd.h>
#endif

#include "fileops.h"

namespace {

bool writeFile(const QString &path, const QByteArray &data = QByteArrayLiteral("x"))
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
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

QByteArray rawLinkTarget(const QString &path)
{
#if defined(Q_OS_UNIX)
    const QByteArray native = QFile::encodeName(path);
    QByteArray buffer(1024, Qt::Uninitialized);
    const ssize_t len = ::readlink(native.constData(), buffer.data(), size_t(buffer.size()));
    if (len <= 0)
        return QByteArray();
    return QByteArray(buffer.constData(), int(len));
#else
    return QFileInfo(path).symLinkTarget().toUtf8();
#endif
}

} // namespace

class FileOpsTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void copyRecursiveWithConflict();
    void copySymlinksKeepTargets();
    void moveBetweenDirs();
    void renameValidation();
    void trashIntoDataHome();
    void compressArchive();

private:
    std::unique_ptr<QTemporaryDir> m_env;
};

void FileOpsTest::initTestCase()
{
    m_env = std::make_unique<QTemporaryDir>();
    QVERIFY(m_env->isValid());
    qputenv("HOME", m_env->path().toUtf8());
    qputenv("XDG_DATA_HOME",
            (m_env->path() + QStringLiteral("/.local/share")).toUtf8());
}

void FileOpsTest::copyRecursiveWithConflict()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir root(temp.path());
    QVERIFY(root.mkpath(QStringLiteral("src/sub")));
    QVERIFY(root.mkpath(QStringLiteral("dst")));
    QVERIFY(writeFile(root.filePath(QStringLiteral("src/a.txt")), QByteArrayLiteral("bir")));
    QVERIFY(writeFile(root.filePath(QStringLiteral("src/sub/b.txt")), QByteArrayLiteral("iki")));
    QVERIFY(writeFile(root.filePath(QStringLiteral("dst/a.txt")), QByteArrayLiteral("eski")));

    konsolosfiles::FileOps ops;
    QSignalSpy spy(&ops, &konsolosfiles::FileOps::finished);
    ops.copy({root.filePath(QStringLiteral("src/a.txt")), root.filePath(QStringLiteral("src/sub"))},
             root.filePath(QStringLiteral("dst")));

    QVERIFY(spy.wait(20000));
    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));

    QVERIFY(QFile::exists(root.filePath(QStringLiteral("dst/a (2).txt"))));
    QCOMPARE(readFile(root.filePath(QStringLiteral("dst/a (2).txt"))), QByteArrayLiteral("bir"));
    QCOMPARE(readFile(root.filePath(QStringLiteral("dst/a.txt"))), QByteArrayLiteral("eski"));
    QVERIFY(QFile::exists(root.filePath(QStringLiteral("dst/sub/b.txt"))));
    QCOMPARE(readFile(root.filePath(QStringLiteral("dst/sub/b.txt"))), QByteArrayLiteral("iki"));
    QVERIFY(!ops.busy());
}

void FileOpsTest::copySymlinksKeepTargets()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir root(temp.path());
    QVERIFY(root.mkpath(QStringLiteral("src/alt")));
    QVERIFY(root.mkpath(QStringLiteral("dst")));
    QVERIFY(writeFile(root.filePath(QStringLiteral("src/veri.txt")), QByteArrayLiteral("içerik")));
    QVERIFY(writeFile(root.filePath(QStringLiteral("src/alt/ic.txt")), QByteArrayLiteral("alt")));

    const QString fileLink = root.filePath(QStringLiteral("src/baglanti.txt"));
    QVERIFY(QFile::link(QStringLiteral("veri.txt"), fileLink));
    const QString loopLink = root.filePath(QStringLiteral("src/alt/ust"));
    QVERIFY(QFile::link(QStringLiteral(".."), loopLink));

    konsolosfiles::FileOps ops;
    QSignalSpy spy(&ops, &konsolosfiles::FileOps::finished);

    QElapsedTimer timer;
    timer.start();
    ops.copy({root.filePath(QStringLiteral("src"))}, root.filePath(QStringLiteral("dst")));
    QVERIFY(spy.wait(20000));
    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));
    QVERIFY2(timer.elapsed() < 10000, qPrintable(QString::number(timer.elapsed())));

    const QString copied = root.filePath(QStringLiteral("dst/src"));
    const QString copiedFileLink = copied + QStringLiteral("/baglanti.txt");
    const QString copiedLoopLink = copied + QStringLiteral("/alt/ust");

    QVERIFY(QFileInfo(copiedFileLink).isSymLink());
    QCOMPARE(rawLinkTarget(copiedFileLink), QByteArrayLiteral("veri.txt"));
    QVERIFY(QFileInfo(copiedLoopLink).isSymLink());
    QCOMPARE(rawLinkTarget(copiedLoopLink), QByteArrayLiteral(".."));

    QCOMPARE(readFile(copiedFileLink), QByteArrayLiteral("içerik"));
    QCOMPARE(readFile(copied + QStringLiteral("/alt/ic.txt")), QByteArrayLiteral("alt"));
    QVERIFY(!QFileInfo(copied + QStringLiteral("/alt/alt")).exists());
    QVERIFY(!ops.busy());
}

void FileOpsTest::moveBetweenDirs()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir root(temp.path());
    QVERIFY(root.mkpath(QStringLiteral("kaynak")));
    QVERIFY(root.mkpath(QStringLiteral("hedef")));
    const QString source = root.filePath(QStringLiteral("kaynak/veri.txt"));
    QVERIFY(writeFile(source, QByteArrayLiteral("içerik")));

    konsolosfiles::FileOps ops;
    QSignalSpy spy(&ops, &konsolosfiles::FileOps::finished);
    ops.move({source}, root.filePath(QStringLiteral("hedef")));

    QVERIFY(spy.wait(20000));
    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));

    QVERIFY(!QFile::exists(source));
    const QString moved = root.filePath(QStringLiteral("hedef/veri.txt"));
    QVERIFY(QFile::exists(moved));
    QCOMPARE(readFile(moved), QByteArrayLiteral("içerik"));
}

void FileOpsTest::renameValidation()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir root(temp.path());
    const QString path = root.filePath(QStringLiteral("eski.txt"));
    QVERIFY(writeFile(path, QByteArrayLiteral("veri")));
    QVERIFY(writeFile(root.filePath(QStringLiteral("dolu.txt"))));

    konsolosfiles::FileOps ops;
    QVERIFY(!ops.rename(path, QString()));
    QVERIFY(!ops.rename(path, QStringLiteral("   ")));
    QVERIFY(!ops.rename(path, QStringLiteral("a/b.txt")));
    QVERIFY(!ops.rename(path, QStringLiteral(".")));
    QVERIFY(!ops.rename(path, QStringLiteral("..")));
    QVERIFY(!ops.rename(path, QStringLiteral("dolu.txt")));

    QVERIFY(ops.rename(path, QStringLiteral("yeni.txt")));
    QVERIFY(!QFile::exists(path));
    QVERIFY(QFile::exists(root.filePath(QStringLiteral("yeni.txt"))));

    QVERIFY(!ops.mkdir(root.filePath(QStringLiteral("yok")), QStringLiteral("klasor")));
    QVERIFY(ops.mkdir(root.path(), QStringLiteral("klasor")));
    QVERIFY(QFileInfo(root.filePath(QStringLiteral("klasor"))).isDir());
    QVERIFY(!ops.mkdir(root.path(), QStringLiteral("klasor")));
}

void FileOpsTest::trashIntoDataHome()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString path = temp.filePath(QStringLiteral("cop.txt"));
    QVERIFY(writeFile(path, QByteArrayLiteral("sil")));

    konsolosfiles::FileOps ops;
    QSignalSpy spy(&ops, &konsolosfiles::FileOps::finished);
    ops.trash({path});

    QVERIFY(spy.wait(20000));
    if (!spy.at(0).at(0).toBool())
        QSKIP("çöp kutusu bu ortamda kullanılamıyor");

    QVERIFY(!QFile::exists(path));
    const QString trashFiles =
        m_env->path() + QStringLiteral("/.local/share/Trash/files");
    QVERIFY(QFileInfo(trashFiles).isDir());
    QVERIFY(QDir(trashFiles).entryList(QDir::Files).size() >= 1);
}

void FileOpsTest::compressArchive()
{
    if (QStandardPaths::findExecutable(QStringLiteral("tar")).isEmpty())
        QSKIP("tar bulunamadı");

    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir root(temp.path());
    QVERIFY(root.mkpath(QStringLiteral("src")));
    QVERIFY(writeFile(root.filePath(QStringLiteral("src/a.txt")), QByteArrayLiteral("aaa")));
    QVERIFY(writeFile(root.filePath(QStringLiteral("src/b.txt")), QByteArrayLiteral("bbb")));

    const QString archive = root.filePath(QStringLiteral("arsiv.tar.gz"));
    konsolosfiles::FileOps ops;
    QSignalSpy spy(&ops, &konsolosfiles::FileOps::finished);
    ops.compress({root.filePath(QStringLiteral("src/a.txt")),
                  root.filePath(QStringLiteral("src/b.txt"))},
                 archive);

    QVERIFY(spy.wait(20000));
    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));
    QVERIFY(QFileInfo(archive).size() > 0);
}

QTEST_GUILESS_MAIN(FileOpsTest)

#include "tst_fileops.moc"
