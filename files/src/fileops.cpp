#include "fileops.h"

#include "dirmodel.h"
#include "netmounts.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#include <QThread>

#include <atomic>

#if defined(Q_OS_UNIX)
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#endif

namespace konsolosfiles {
namespace {

using DirKey = QPair<quint64, quint64>;

QString joinPath(const QString &dir, const QString &name)
{
    if (dir.isEmpty())
        return name;
    if (dir.endsWith(QLatin1Char('/')))
        return dir + name;
    return dir + QLatin1Char('/') + name;
}

// True also for dangling links, which QFileInfo::exists() reports as missing.
bool pathExists(const QString &path)
{
    const QFileInfo info(path);
    return info.exists() || info.isSymLink();
}

QString uniqueName(const QString &dir, const QString &name, bool isDir)
{
    if (!pathExists(joinPath(dir, name)))
        return name;

    QString base = name;
    QString extension;
    if (!isDir) {
        const int dot = name.lastIndexOf(QLatin1Char('.'));
        if (dot > 0) {
            base = name.left(dot);
            extension = name.mid(dot);
        }
    }
    for (int i = 2; i < 1000; ++i) {
        const QString candidate = QStringLiteral("%1 (%2)%3").arg(base).arg(i).arg(extension);
        if (!pathExists(joinPath(dir, candidate)))
            return candidate;
    }
    return name;
}

// Raw link target: relative targets stay relative.
QString readLinkTarget(const QString &path)
{
#if defined(Q_OS_UNIX)
    const QByteArray native = QFile::encodeName(path);
    QByteArray buffer(1024, Qt::Uninitialized);
    for (;;) {
        const ssize_t len =
            ::readlink(native.constData(), buffer.data(), size_t(buffer.size()));
        if (len < 0)
            return QString();
        if (qint64(len) < qint64(buffer.size()))
            return QFile::decodeName(QByteArray(buffer.constData(), int(len)));
        if (buffer.size() >= 64 * 1024)
            return QString();
        buffer.resize(buffer.size() * 2);
    }
#else
    return QFileInfo(path).symLinkTarget();
#endif
}

bool dirKey(const QString &path, DirKey *key)
{
#if defined(Q_OS_UNIX)
    struct stat st;
    const QByteArray native = QFile::encodeName(path);
    if (::stat(native.constData(), &st) != 0)
        return false;
    *key = qMakePair(quint64(st.st_dev), quint64(st.st_ino));
    return true;
#else
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (canonical.isEmpty())
        return false;
    *key = qMakePair(quint64(0), quint64(qHash(canonical)));
    return true;
#endif
}

// Directory reading with error checks: QDir::entryInfoList returns an empty list on
// an I/O error. errno is cleared first and checked after readdir.
#if defined(Q_OS_UNIX)
bool listDirectory(const QString &path, QList<QByteArray> *names)
{
    const QByteArray native = QFile::encodeName(path);
    DIR *dir = ::opendir(native.constData());
    if (!dir)
        return false;

    bool ok = true;
    for (;;) {
        errno = 0;
        struct dirent *entry = ::readdir(dir);
        if (!entry) {
            ok = (errno == 0);
            break;
        }
        const QByteArray name(entry->d_name);
        if (name == "." || name == "..")
            continue;
        names->append(name);
    }
    ::closedir(dir);
    return ok;
}
#else
bool listDirectory(const QString &path, QList<QByteArray> *names)
{
    const QFileInfoList infos = QDir(path).entryInfoList(
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const QFileInfo &info : infos)
        names->append(QFile::encodeName(info.fileName()));
    return true;
}
#endif

struct TreeCounts {
    qint64 files = 0;
    qint64 dirs = 0;
    qint64 links = 0;
    qint64 bytes = 0;

    bool operator==(const TreeCounts &other) const
    {
        return files == other.files && dirs == other.dirs && links == other.links
            && bytes == other.bytes;
    }
};

// Links are not followed; a listing error makes the count fail as well.
bool countTree(const QString &path, TreeCounts *counts)
{
    const QFileInfo info(path);
    if (info.isSymLink()) {
        ++counts->links;
        return true;
    }
    if (!info.exists())
        return false;
    if (info.isDir()) {
        ++counts->dirs;
        QList<QByteArray> names;
        if (!listDirectory(path, &names))
            return false;
        for (const QByteArray &name : names) {
            if (!countTree(joinPath(path, QFile::decodeName(name)), counts))
                return false;
        }
        return true;
    }
    ++counts->files;
    counts->bytes += qMax<qint64>(0, info.size());
    return true;
}

// Only renames. QFile::rename copies and deletes the source by itself across disks
// and misses a write error at close, so it is not used for moving.
bool renameOnly(const QString &from, const QString &to)
{
#if defined(Q_OS_UNIX)
    return ::rename(QFile::encodeName(from).constData(), QFile::encodeName(to).constData()) == 0;
#else
    return QFile::rename(from, to);
#endif
}

// Link targets are never counted.
qint64 treeSize(const QString &path)
{
    TreeCounts counts;
    if (!countTree(path, &counts))
        return 0;
    return counts.bytes;
}

void setModified(const QString &path, const QDateTime &when)
{
    if (!when.isValid())
        return;
#if defined(Q_OS_UNIX)
    struct timespec times[2];
    times[0].tv_sec = 0;
    times[0].tv_nsec = UTIME_OMIT;
    times[1].tv_sec = when.toSecsSinceEpoch();
    times[1].tv_nsec = 0;
    const QByteArray native = QFile::encodeName(path);
    (void)::utimensat(AT_FDCWD, native.constData(), times, AT_SYMLINK_NOFOLLOW);
#else
    QFile file(path);
    if (file.open(QIODevice::ReadWrite))
        file.setFileTime(when, QFileDevice::FileModificationTime);
#endif
}

QString commonParent(const QStringList &paths)
{
    if (paths.isEmpty())
        return QString();

    QString common = QFileInfo(paths.first()).absolutePath();
    for (const QString &path : paths) {
        const QString dir = QFileInfo(path).absolutePath();
        while (common != QLatin1String("/") && dir != common
               && !dir.startsWith(common + QLatin1Char('/'))) {
            const int slash = common.lastIndexOf(QLatin1Char('/'));
            if (slash <= 0) {
                common = QStringLiteral("/");
                break;
            }
            common = common.left(slash);
        }
    }
    return common;
}

// Links are removed without following them; uses lstat/unlink/rmdir.
#if defined(Q_OS_UNIX)
bool removeTreeNoFollow(const QString &path)
{
    const QByteArray native = QFile::encodeName(path);
    struct stat info;
    if (::lstat(native.constData(), &info) != 0)
        return false;

    if (!S_ISDIR(info.st_mode))
        return ::unlink(native.constData()) == 0;

    const QFileInfoList children = QDir(path).entryInfoList(
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const QFileInfo &child : children) {
        if (!removeTreeNoFollow(child.absoluteFilePath()))
            return false;
    }
    return ::rmdir(native.constData()) == 0;
}
#else
bool removeTreeNoFollow(const QString &path)
{
    const QFileInfo info(path);
    if (info.isSymLink() || !info.isDir())
        return QFile::remove(path);

    const QFileInfoList children = QDir(path).entryInfoList(
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const QFileInfo &child : children) {
        if (!removeTreeNoFollow(child.absoluteFilePath()))
            return false;
    }
    return QDir().rmdir(path);
}
#endif

// The parent of the path to delete is resolved to its real path; the last part is
// not, so a link is deleted as a link. Returns an empty string if the parent is not
// on a network mount point.
QString resolvedDeleteTarget(const QString &path, const QStringList &canonicalMounts)
{
    const QFileInfo info(path);
    const QString name = info.fileName();
    if (name.isEmpty() || name == QLatin1String(".") || name == QLatin1String(".."))
        return QString();

    const QString canonicalParent = QFileInfo(info.absolutePath()).canonicalFilePath();
    if (canonicalParent.isEmpty())
        return QString();
    if (!NetMounts::isUnderMount(canonicalParent, canonicalMounts))
        return QString();

    const QString target = joinPath(canonicalParent, name);
    if (canonicalMounts.contains(target))
        return QString();
    return target;
}

} // namespace

class FileOpsWorker : public QObject
{
    Q_OBJECT
public:
    explicit FileOpsWorker(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

    // Test hooks: force the copy path of a move, and an error at close.
    static inline bool s_forceCopyPath = false;
    static inline bool s_failClose = false;

    void requestCancel() { m_cancel.store(true); }
    // Reset by the side that starts the job: if the worker did it, a cancel at the start would be lost.
    void clearCancel() { m_cancel.store(false); }

    void doCopy(const QStringList &sources, const QString &destDir, bool moveMode);
    void doTrash(const QStringList &paths);
    void doRemovePermanently(const QStringList &paths);
    void doCompress(const QStringList &paths, const QString &archivePath);
    void doRename(const QString &path, const QString &newName);
    void doMkdir(const QString &parent, const QString &name);

signals:
    void progress(double fraction, qint64 bytes, qint64 elapsedMs, const QString &text);
    void finished(bool ok, const QString &message);

private:
    bool copyEntry(const QString &src, const QString &destDir, QString *createdTarget);
    bool moveEntry(const QString &src, const QString &destDir);
    bool copyFile(const QString &src, const QString &dst);
    bool copySymLink(const QString &src, const QString &dst);
    void tick(bool force);

    std::atomic_bool m_cancel{false};
    QElapsedTimer m_clock;
    qint64 m_total = 0;
    qint64 m_done = 0;
    qint64 m_lastTick = -1;
    int m_item = 0;
    int m_items = 0;
    QString m_text;
    QString m_errorText;
    QSet<DirKey> m_visitedDirs;
};

void FileOpsWorker::tick(bool force)
{
    const qint64 elapsed = m_clock.isValid() ? m_clock.elapsed() : 0;
    if (!force && elapsed - m_lastTick < 150)
        return;
    m_lastTick = elapsed;

    double fraction = 0.0;
    if (m_total > 0)
        fraction = double(m_done) / double(m_total);
    else if (m_items > 0)
        fraction = double(m_item) / double(m_items);
    fraction = qBound(0.0, fraction, 1.0);

    emit progress(fraction, m_done, elapsed, m_text);
}

bool FileOpsWorker::copyFile(const QString &src, const QString &dst)
{
    QFile in(src);
    if (!in.open(QIODevice::ReadOnly))
        return false;

    // Size at open; for regular files a short copy counts as an error.
    const qint64 expected = in.size();

    QFile out(dst);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    bool ok = true;
    qint64 copied = 0;
    QByteArray buffer(256 * 1024, Qt::Uninitialized);
    for (;;) {
        if (m_cancel.load()) {
            ok = false;
            break;
        }
        const qint64 read = in.read(buffer.data(), buffer.size());
        if (read < 0) {
            ok = false;
            break;
        }
        // End of file: atEnd() is not reliable for /proc and sshfs.
        if (read == 0)
            break;
        if (out.write(buffer.constData(), read) != read) {
            ok = false;
            break;
        }
        copied += read;
        m_done += read;
        tick(false);
    }

    if (ok && in.error() != QFileDevice::NoError)
        ok = false;
    if (ok && expected > 0 && copied < expected)
        ok = false;
    if (ok && !out.flush())
        ok = false;
#if defined(Q_OS_UNIX)
    if (ok && ::fsync(int(out.handle())) != 0)
        ok = false;
#endif
    if (ok && s_failClose)
        ok = false;

    out.close();
    if (ok && out.error() != QFileDevice::NoError)
        ok = false;

    if (!ok) {
        QFile::remove(dst);
        return false;
    }
    return true;
}

bool FileOpsWorker::copySymLink(const QString &src, const QString &dst)
{
    const QString linkTarget = readLinkTarget(src);
    if (linkTarget.isEmpty())
        return false;
    if (pathExists(dst))
        QFile::remove(dst);
    return QFile::link(linkTarget, dst);
}

bool FileOpsWorker::copyEntry(const QString &src, const QString &destDir, QString *createdTarget)
{
    const QFileInfo info(src);
    if (!info.exists() && !info.isSymLink())
        return false;

    // Links are recreated as links; their targets are never walked.
    if (info.isSymLink()) {
        const QString linkPath =
            joinPath(destDir, uniqueName(destDir, info.fileName(), false));
        if (pathExists(linkPath))
            return false;
        if (!copySymLink(src, linkPath))
            return false;
        if (createdTarget)
            *createdTarget = linkPath;
        return true;
    }

    const QString targetName = uniqueName(destDir, info.fileName(), info.isDir());
    const QString target = joinPath(destDir, targetName);

    if (info.isDir()) {
        // Cycle guard: skip a directory already copied in this run.
        DirKey key;
        if (dirKey(src, &key)) {
            if (m_visitedDirs.contains(key))
                return true;
            m_visitedDirs.insert(key);
        }
        // uniqueName guarantees that the target is free; if it exists, it is not ours.
        if (pathExists(target))
            return false;
        if (!QDir().mkpath(target))
            return false;
        if (createdTarget)
            *createdTarget = target;

        QList<QByteArray> names;
        if (!listDirectory(src, &names))
            return false;
        for (const QByteArray &name : names) {
            if (m_cancel.load())
                return false;
            if (!copyEntry(joinPath(src, QFile::decodeName(name)), target, nullptr))
                return false;
        }
        QFile::setPermissions(target, QFile::permissions(src));
        setModified(target, info.lastModified());
        return true;
    }

    if (pathExists(target))
        return false;
    if (createdTarget)
        *createdTarget = target;
    if (!copyFile(src, target))
        return false;
    QFile::setPermissions(target, QFile::permissions(src));
    setModified(target, info.lastModified());
    return true;
}

bool FileOpsWorker::moveEntry(const QString &src, const QString &destDir)
{
    const QFileInfo info(src);
    if (!info.exists() && !info.isSymLink())
        return false;

    const bool isDir = info.isDir() && !info.isSymLink();
    const qint64 size = treeSize(src);
    const QString targetName = uniqueName(destDir, info.fileName(), isDir);
    const QString target = joinPath(destDir, targetName);

    // The target name is free (uniqueName); rename is enough within one file system.
    if (!s_forceCopyPath && !pathExists(target) && renameOnly(src, target)) {
        m_done += size;
        tick(false);
        return true;
    }

    // Moving across devices: copy first, verify, then delete the source.
    QString created;
    if (!copyEntry(src, destDir, &created)) {
        if (!created.isEmpty())
            removeTreeNoFollow(created);
        return false;
    }

    TreeCounts sourceCounts;
    TreeCounts targetCounts;
    const bool verified = !created.isEmpty() && countTree(src, &sourceCounts)
        && countTree(created, &targetCounts) && sourceCounts == targetCounts;
    if (!verified) {
        if (!created.isEmpty())
            removeTreeNoFollow(created);
        m_errorText = QCoreApplication::translate("FileOps", "Taşınamadı: %1 yerinde duruyor")
                          .arg(info.fileName());
        return false;
    }

    if (!removeTreeNoFollow(src)) {
        m_errorText = QCoreApplication::translate("FileOps", "Kopyalandı ama eskisi silinemedi: %1")
                          .arg(info.fileName());
        return false;
    }
    return true;
}

void FileOpsWorker::doCopy(const QStringList &sources, const QString &destDir, bool moveMode)
{
    m_clock.start();
    m_total = 0;
    m_done = 0;
    m_item = 0;
    m_items = int(sources.size());
    m_lastTick = -1;
    m_visitedDirs.clear();
    m_errorText.clear();

    const QFileInfo destInfo(destDir);
    if (!destInfo.isDir()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Hedef klasör yok"));
        return;
    }

    // A folder cannot be copied into itself: compare the real paths.
    const QString destCanonical = destInfo.canonicalFilePath();
    for (const QString &source : sources) {
        const QFileInfo sourceInfo(source);
        if (!sourceInfo.isDir() || sourceInfo.isSymLink())
            continue;
        const QString sourceCanonical = sourceInfo.canonicalFilePath();
        if (sourceCanonical.isEmpty() || destCanonical.isEmpty())
            continue;
        if (destCanonical == sourceCanonical
            || destCanonical.startsWith(sourceCanonical + QLatin1Char('/'))) {
            emit finished(false,
                          QCoreApplication::translate("FileOps", "Klasör kendi içine kopyalanamaz"));
            return;
        }
    }

    // Moving something to the folder it is already in does nothing.
    QStringList items = sources;
    if (moveMode) {
        const QString destClean = QDir::cleanPath(destInfo.absoluteFilePath());
        for (int i = int(items.size()) - 1; i >= 0; --i) {
            const QString parent = QDir::cleanPath(QFileInfo(items.at(i)).absolutePath());
            if (parent == destClean)
                items.removeAt(i);
        }
    }

    m_items = int(items.size());
    if (items.isEmpty()) {
        emit finished(true, QCoreApplication::translate("FileOps", "Öğe zaten bu klasörde"));
        return;
    }

    for (const QString &source : items)
        m_total += treeSize(source);

    for (int i = 0; i < items.size(); ++i) {
        m_item = i;
        m_text = moveMode ? QCoreApplication::translate("FileOps", "Taşınıyor %1/%2").arg(i + 1).arg(items.size())
                          : QCoreApplication::translate("FileOps", "Kopyalanıyor %1/%2").arg(i + 1).arg(items.size());
        tick(true);

        m_visitedDirs.clear();
        QString created;
        const bool ok = moveMode ? moveEntry(items.at(i), destDir)
                                 : copyEntry(items.at(i), destDir, &created);
        if (!ok) {
            // Only the partial target created by this job is deleted.
            if (!moveMode && !created.isEmpty())
                removeTreeNoFollow(created);
            if (m_cancel.load()) {
                emit finished(false, QCoreApplication::translate("FileOps", "İptal edildi"));
                return;
            }
            if (!m_errorText.isEmpty()) {
                emit finished(false, m_errorText);
                return;
            }
            emit finished(false, QCoreApplication::translate("FileOps", "%1 kopyalanamadı")
                                     .arg(QFileInfo(items.at(i)).fileName()));
            return;
        }
    }

    m_item = m_items;
    m_done = m_total;
    tick(true);
    emit finished(true, moveMode ? QCoreApplication::translate("FileOps", "%1 öğe taşındı").arg(items.size())
                                 : QCoreApplication::translate("FileOps", "%1 öğe kopyalandı").arg(items.size()));
}

void FileOpsWorker::doTrash(const QStringList &paths)
{
    m_clock.start();
    m_total = 0;
    m_done = 0;
    m_item = 0;
    m_items = int(paths.size());
    m_lastTick = -1;

    QStringList failed;
    for (int i = 0; i < paths.size(); ++i) {
        if (m_cancel.load())
            break;
        m_item = i;
        m_text = QCoreApplication::translate("FileOps", "Çöpe atılıyor %1/%2").arg(i + 1).arg(paths.size());
        tick(true);

        QString reason;
        if (!QFile::moveToTrash(paths.at(i), &reason))
            failed.append(paths.at(i));
        m_done = i + 1;
    }

    if (m_cancel.load()) {
        emit finished(false, QCoreApplication::translate("FileOps", "İptal edildi"));
        return;
    }
    if (!failed.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "%1 öğe çöpe atılamadı").arg(failed.size()));
        return;
    }
    emit finished(true, QCoreApplication::translate("FileOps", "%1 öğe çöpe atıldı").arg(paths.size()));
}

void FileOpsWorker::doRemovePermanently(const QStringList &paths)
{
    m_clock.start();
    m_total = 0;
    m_done = 0;
    m_item = 0;
    m_items = int(paths.size());
    m_lastTick = -1;

    if (paths.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Seçim yok"));
        return;
    }

    const QStringList mounts = NetMounts::networkMountPoints();
    if (mounts.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Ağ klasörü yok"));
        return;
    }

    // Real paths of the mount points; symbolic links are resolved here.
    QStringList canonicalMounts;
    for (const QString &mount : mounts) {
        const QString canonical = QFileInfo(mount).canonicalFilePath();
        if (!canonical.isEmpty())
            canonicalMounts.append(canonical);
    }
    if (canonicalMounts.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Ağ klasörü yok"));
        return;
    }

    // All paths are checked before the first item is deleted.
    QStringList targets;
    for (const QString &path : paths) {
        const QString clean = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
        if (mounts.contains(clean) || canonicalMounts.contains(clean)) {
            emit finished(false, QCoreApplication::translate("FileOps", "Bağlama noktası silinemez"));
            return;
        }
        const QString target = resolvedDeleteTarget(path, canonicalMounts);
        if (target.isEmpty()) {
            emit finished(false,
                          QCoreApplication::translate("FileOps", "Öğe ağ klasörünün dışında, silinmedi: %1").arg(path));
            return;
        }
        targets.append(target);
    }

    int removed = 0;
    for (int i = 0; i < paths.size(); ++i) {
        if (m_cancel.load()) {
            emit finished(false, QCoreApplication::translate("FileOps", "İptal edildi"));
            return;
        }
        m_item = i;
        m_text = QCoreApplication::translate("FileOps", "Siliniyor %1/%2").arg(i + 1).arg(paths.size());
        tick(true);

        // The real location is checked again right before deleting.
        const QString target = resolvedDeleteTarget(paths.at(i), canonicalMounts);
        if (target.isEmpty() || target != targets.at(i)) {
            emit finished(false,
                          QCoreApplication::translate("FileOps", "Öğe ağ klasörünün dışında, silinmedi: %1").arg(paths.at(i)));
            return;
        }
        if (!removeTreeNoFollow(target)) {
            emit finished(false, QCoreApplication::translate("FileOps", "%1 silinemedi").arg(QFileInfo(target).fileName()));
            return;
        }
        ++removed;
        m_done = i + 1;
    }

    m_item = m_items;
    m_total = qMax<qint64>(1, qint64(m_items));
    m_done = m_total;
    tick(true);
    emit finished(true, QCoreApplication::translate("FileOps", "%1 öğe kalıcı olarak silindi").arg(removed));
}

void FileOpsWorker::doCompress(const QStringList &paths, const QString &archivePath)
{
    m_clock.start();
    m_total = 0;
    m_done = 0;
    m_items = 1;
    m_item = 0;
    m_lastTick = -1;

    if (paths.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Sıkıştırılacak öğe yok"));
        return;
    }
    if (QFileInfo::exists(archivePath)) {
        emit finished(false, QCoreApplication::translate("FileOps", "Arşiv zaten var"));
        return;
    }
    if (QStandardPaths::findExecutable(QStringLiteral("tar")).isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "tar bulunamadı"));
        return;
    }

    const QString parent = commonParent(paths);
    QStringList names;
    for (const QString &path : paths)
        names.append(QDir(parent).relativeFilePath(QFileInfo(path).absoluteFilePath()));

    m_text = QCoreApplication::translate("FileOps", "Sıkıştırılıyor");
    tick(true);

    QProcess process;
    process.setProgram(QStringLiteral("tar"));
    process.setArguments(QStringList{QStringLiteral("czf"), archivePath, QStringLiteral("-C"),
                                     parent, QStringLiteral("--")}
                         + names);   // "--": a name starting with "-" must not be taken for an option
    process.start();
    if (!process.waitForStarted(5000)) {
        emit finished(false, QCoreApplication::translate("FileOps", "tar başlatılamadı"));
        return;
    }

    while (process.state() != QProcess::NotRunning) {
        if (m_cancel.load()) {
            process.kill();
            process.waitForFinished(3000);
            QFile::remove(archivePath);
            emit finished(false, QCoreApplication::translate("FileOps", "İptal edildi"));
            return;
        }
        process.waitForFinished(200);
    }

    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        QFile::remove(archivePath);
        emit finished(false, QCoreApplication::translate("FileOps", "Arşiv oluşturulamadı"));
        return;
    }

    m_done = 1;
    m_total = 1;
    tick(true);
    emit finished(true, QCoreApplication::translate("FileOps", "%1 oluşturuldu").arg(QFileInfo(archivePath).fileName()));
}

void FileOpsWorker::doRename(const QString &path, const QString &newName)
{
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Öğe bulunamadı"));
        return;
    }

    const QString target = joinPath(info.absolutePath(), newName);
    if (target == info.absoluteFilePath()) {
        emit finished(true, QCoreApplication::translate("FileOps", "Ad aynı"));
        return;
    }
    if (pathExists(target)) {
        emit finished(false, QCoreApplication::translate("FileOps", "Bu ad zaten var"));
        return;
    }
    if (!QFile::rename(info.absoluteFilePath(), target)) {
        emit finished(false, QCoreApplication::translate("FileOps", "Ad değiştirilemedi"));
        return;
    }

    emit finished(true, QCoreApplication::translate("FileOps", "%1 olarak adlandırıldı").arg(newName));
}

void FileOpsWorker::doMkdir(const QString &parent, const QString &name)
{
    if (!QFileInfo(parent).isDir()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Klasör yok"));
        return;
    }
    if (pathExists(joinPath(parent, name))) {
        emit finished(false, QCoreApplication::translate("FileOps", "Bu ad zaten var"));
        return;
    }
    if (!QDir(parent).mkdir(name)) {
        emit finished(false, QCoreApplication::translate("FileOps", "Klasör oluşturulamadı"));
        return;
    }

    emit finished(true, QCoreApplication::translate("FileOps", "%1 oluşturuldu").arg(name));
}

FileOps::FileOps(QObject *parent)
    : QObject(parent)
{
    m_thread = new QThread(this);
    auto *worker = new FileOpsWorker;
    worker->moveToThread(m_thread);
    m_worker = worker;

    connect(worker, &FileOpsWorker::progress, this, &FileOps::onWorkerProgress,
            Qt::QueuedConnection);
    connect(worker, &FileOpsWorker::finished, this, &FileOps::onWorkerFinished,
            Qt::QueuedConnection);

    m_thread->start();
}

FileOps::~FileOps()
{
    if (auto *worker = static_cast<FileOpsWorker *>(m_worker))
        worker->requestCancel();
    if (m_thread) {
        m_thread->quit();
        m_thread->wait(5000);
    }
    delete m_worker;
    m_worker = nullptr;
}

void FileOps::setForceCopyPathForTests(bool on)
{
    FileOpsWorker::s_forceCopyPath = on;
}

void FileOps::setSimulateCloseFailureForTests(bool on)
{
    FileOpsWorker::s_failClose = on;
}

QString FileOps::speedText() const
{
    if (m_bytesPerSecond <= 0)
        return QString();
    return QCoreApplication::translate("FileOps", "%1/sn").arg(formatSizeText(m_bytesPerSecond, false));
}

bool FileOps::beginJob(const QString &text)
{
    if (m_busy) {
        emit finished(false, QCoreApplication::translate("FileOps", "Başka bir işlem sürüyor"));
        return false;
    }
    m_busy = true;
    m_progress = 0.0;
    m_bytesPerSecond = 0;
    m_jobText = text;

    if (auto *worker = static_cast<FileOpsWorker *>(m_worker))
        worker->clearCancel();
    emit busyChanged();
    emit progressChanged();
    emit speedChanged();
    emit jobTextChanged();
    return true;
}

void FileOps::onWorkerProgress(double fraction, qint64 bytes, qint64 elapsedMs,
                               const QString &text)
{
    m_progress = fraction;
    m_bytesPerSecond = elapsedMs > 0 ? (bytes * 1000) / elapsedMs : 0;
    if (!text.isEmpty() && text != m_jobText) {
        m_jobText = text;
        emit jobTextChanged();
    }
    emit progressChanged();
    emit speedChanged();
}

void FileOps::onWorkerFinished(bool ok, const QString &message)
{
    m_busy = false;
    m_bytesPerSecond = 0;
    if (ok)
        m_progress = 1.0;

    emit busyChanged();
    emit progressChanged();
    emit speedChanged();
    emit finished(ok, message);
}

void FileOps::copy(const QStringList &sources, const QString &destDir)
{
    if (sources.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Seçim yok"));
        return;
    }
    if (!beginJob(QCoreApplication::translate("FileOps", "Kopyalanıyor")))
        return;

    auto *worker = static_cast<FileOpsWorker *>(m_worker);
    QMetaObject::invokeMethod(
        m_worker, [worker, sources, destDir] { worker->doCopy(sources, destDir, false); },
        Qt::QueuedConnection);
}

void FileOps::move(const QStringList &sources, const QString &destDir)
{
    if (sources.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Seçim yok"));
        return;
    }
    if (!beginJob(QCoreApplication::translate("FileOps", "Taşınıyor")))
        return;

    auto *worker = static_cast<FileOpsWorker *>(m_worker);
    QMetaObject::invokeMethod(
        m_worker, [worker, sources, destDir] { worker->doCopy(sources, destDir, true); },
        Qt::QueuedConnection);
}

bool FileOps::rename(const QString &path, const QString &newName)
{
    if (m_busy) {
        emit finished(false, QCoreApplication::translate("FileOps", "Başka bir işlem sürüyor"));
        return false;
    }

    const QString name = newName.trimmed();
    if (name.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Ad boş olamaz"));
        return false;
    }
    if (name.contains(QLatin1Char('/'))) {
        emit finished(false, QCoreApplication::translate("FileOps", "Ad eğik çizgi içeremez"));
        return false;
    }
    if (name == QLatin1String(".") || name == QLatin1String("..")) {
        emit finished(false, QCoreApplication::translate("FileOps", "Geçersiz ad"));
        return false;
    }
    if (path.trimmed().isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Öğe bulunamadı"));
        return false;
    }

    // System calls run in the worker thread; the result comes with finished.
    auto *worker = static_cast<FileOpsWorker *>(m_worker);
    QMetaObject::invokeMethod(
        m_worker, [worker, path, name] { worker->doRename(path, name); }, Qt::QueuedConnection);
    return true;
}

bool FileOps::mkdir(const QString &parent, const QString &name)
{
    if (m_busy) {
        emit finished(false, QCoreApplication::translate("FileOps", "Başka bir işlem sürüyor"));
        return false;
    }

    const QString folder = name.trimmed();
    if (folder.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Ad boş olamaz"));
        return false;
    }
    if (folder.contains(QLatin1Char('/'))) {
        emit finished(false, QCoreApplication::translate("FileOps", "Ad eğik çizgi içeremez"));
        return false;
    }
    if (parent.trimmed().isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Klasör yok"));
        return false;
    }

    auto *worker = static_cast<FileOpsWorker *>(m_worker);
    QMetaObject::invokeMethod(
        m_worker, [worker, parent, folder] { worker->doMkdir(parent, folder); },
        Qt::QueuedConnection);
    return true;
}

void FileOps::trash(const QStringList &paths)
{
    if (paths.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Seçim yok"));
        return;
    }
    if (!beginJob(QCoreApplication::translate("FileOps", "Çöpe atılıyor")))
        return;

    auto *worker = static_cast<FileOpsWorker *>(m_worker);
    QMetaObject::invokeMethod(
        m_worker, [worker, paths] { worker->doTrash(paths); }, Qt::QueuedConnection);
}

void FileOps::removePermanently(const QStringList &paths)
{
    if (paths.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Seçim yok"));
        return;
    }
    if (!beginJob(QCoreApplication::translate("FileOps", "Kalıcı olarak siliniyor")))
        return;

    auto *worker = static_cast<FileOpsWorker *>(m_worker);
    QMetaObject::invokeMethod(
        m_worker, [worker, paths] { worker->doRemovePermanently(paths); },
        Qt::QueuedConnection);
}

void FileOps::compress(const QStringList &paths, const QString &archivePath)
{
    if (paths.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Seçim yok"));
        return;
    }
    if (!beginJob(QCoreApplication::translate("FileOps", "Sıkıştırılıyor")))
        return;

    auto *worker = static_cast<FileOpsWorker *>(m_worker);
    QMetaObject::invokeMethod(
        m_worker, [worker, paths, archivePath] { worker->doCompress(paths, archivePath); },
        Qt::QueuedConnection);
}

void FileOps::cancel()
{
    if (auto *worker = static_cast<FileOpsWorker *>(m_worker))
        worker->requestCancel();
}

void FileOps::setClipboard(const QStringList &paths, bool cut)
{
    m_clipboard = paths;
    m_clipboardCut = cut;
    emit clipboardChanged();
}

void FileOps::paste(const QString &destDir)
{
    if (m_clipboard.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Pano boş"));
        return;
    }
    if (m_busy) {
        emit finished(false, QCoreApplication::translate("FileOps", "Başka bir işlem sürüyor"));
        return;
    }

    const QStringList paths = m_clipboard;
    const bool cut = m_clipboardCut;
    m_clipboard.clear();
    m_clipboardCut = false;
    emit clipboardChanged();

    if (cut)
        move(paths, destDir);
    else
        copy(paths, destDir);
}

} // namespace konsolosfiles

#include "fileops.moc"
