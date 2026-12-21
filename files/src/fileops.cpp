#include "fileops.h"

#include "dirmodel.h"
#include "netmounts.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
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
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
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

// Link targets are never counted.
qint64 treeSize(const QString &path)
{
    const QFileInfo info(path);
    if (info.isSymLink())
        return 0;
    if (!info.exists())
        return 0;
    if (!info.isDir())
        return qMax<qint64>(0, info.size());

    qint64 total = 0;
    QDirIterator it(path, QDir::Files | QDir::Hidden | QDir::System | QDir::NoSymLinks,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        total += qMax<qint64>(0, it.fileInfo().size());
    }
    return total;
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

// Bağlantılar hedefe gitmeden silinir; lstat/unlink/rmdir kullanılır.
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

// Silinecek yolun üst dizini gerçek yoluna çözülür; son bileşen çözülmez,
// böylece bağlantı bağlantı olarak silinir. Üst dizin bir ağ bağlama
// noktasında değilse boş dize döner.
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

    void requestCancel() { m_cancel.store(true); }

    void doCopy(const QStringList &sources, const QString &destDir, bool moveMode);
    void doTrash(const QStringList &paths);
    void doRemovePermanently(const QStringList &paths);
    void doCompress(const QStringList &paths, const QString &archivePath);

signals:
    void progress(double fraction, qint64 bytes, qint64 elapsedMs, const QString &text);
    void finished(bool ok, const QString &message);

private:
    bool copyEntry(const QString &src, const QString &destDir);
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

    QFile out(dst);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    QByteArray buffer(256 * 1024, Qt::Uninitialized);
    while (!in.atEnd()) {
        if (m_cancel.load()) {
            out.close();
            QFile::remove(dst);
            return false;
        }
        const qint64 read = in.read(buffer.data(), buffer.size());
        if (read < 0) {
            out.close();
            QFile::remove(dst);
            return false;
        }
        if (read == 0)
            break;
        if (out.write(buffer.constData(), read) != read) {
            out.close();
            QFile::remove(dst);
            return false;
        }
        m_done += read;
        tick(false);
    }
    out.close();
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

bool FileOpsWorker::copyEntry(const QString &src, const QString &destDir)
{
    const QFileInfo info(src);
    if (!info.exists() && !info.isSymLink())
        return false;

    // Links are recreated as links; their targets are never walked.
    if (info.isSymLink()) {
        const QString linkPath =
            joinPath(destDir, uniqueName(destDir, info.fileName(), false));
        return copySymLink(src, linkPath);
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
        if (!QDir().mkpath(target))
            return false;
        const QFileInfoList entries = QDir(src).entryInfoList(
            QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        for (const QFileInfo &entry : entries) {
            if (m_cancel.load())
                return false;
            if (!copyEntry(entry.absoluteFilePath(), target))
                return false;
        }
        QFile::setPermissions(target, QFile::permissions(src));
        setModified(target, info.lastModified());
        return true;
    }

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

    const qint64 size = treeSize(src);
    const bool isDir = info.isDir() && !info.isSymLink();
    const QString targetName = uniqueName(destDir, info.fileName(), isDir);
    const QString target = joinPath(destDir, targetName);

    if (QFile::rename(src, target)) {
        m_done += size;
        tick(false);
        return true;
    }

    if (!copyEntry(src, destDir))
        return false;

    if (isDir)
        QDir(src).removeRecursively();
    else
        QFile::remove(src);
    return true;
}

void FileOpsWorker::doCopy(const QStringList &sources, const QString &destDir, bool moveMode)
{
    m_cancel.store(false);
    m_clock.start();
    m_total = 0;
    m_done = 0;
    m_item = 0;
    m_items = int(sources.size());
    m_lastTick = -1;
    m_visitedDirs.clear();

    if (!QFileInfo(destDir).isDir()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Hedef klasör yok"));
        return;
    }

    for (const QString &source : sources)
        m_total += treeSize(source);

    for (int i = 0; i < sources.size(); ++i) {
        m_item = i;
        m_text = moveMode ? QCoreApplication::translate("FileOps", "Taşınıyor %1/%2").arg(i + 1).arg(sources.size())
                          : QCoreApplication::translate("FileOps", "Kopyalanıyor %1/%2").arg(i + 1).arg(sources.size());
        tick(true);

        m_visitedDirs.clear();
        const bool ok = moveMode ? moveEntry(sources.at(i), destDir)
                                 : copyEntry(sources.at(i), destDir);
        if (!ok) {
            emit finished(false, m_cancel.load()
                                     ? QCoreApplication::translate("FileOps", "İptal edildi")
                                     : QCoreApplication::translate("FileOps", "%1 kopyalanamadı")
                                           .arg(QFileInfo(sources.at(i)).fileName()));
            return;
        }
    }

    m_item = m_items;
    m_done = m_total;
    tick(true);
    emit finished(true, moveMode ? QCoreApplication::translate("FileOps", "%1 öğe taşındı").arg(sources.size())
                                 : QCoreApplication::translate("FileOps", "%1 öğe kopyalandı").arg(sources.size()));
}

void FileOpsWorker::doTrash(const QStringList &paths)
{
    m_cancel.store(false);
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
    m_cancel.store(false);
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

    const QStringList mounts = NetMounts::sshfsMountPoints();
    if (mounts.isEmpty()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Ağ klasörü yok"));
        return;
    }

    // Bağlama noktalarının gerçek yolları; sembolik bağlar burada çözülür.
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

    // İlk öğe silinmeden önce tüm yollar denetlenir.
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

        // Silmeden hemen önce gerçek konum yeniden denetlenir.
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
    m_cancel.store(false);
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
                                     parent}
                         + names);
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

    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Öğe bulunamadı"));
        return false;
    }

    const QString target = joinPath(info.absolutePath(), name);
    if (target == info.absoluteFilePath()) {
        emit finished(true, QCoreApplication::translate("FileOps", "Ad aynı"));
        return true;
    }
    if (pathExists(target)) {
        emit finished(false, QCoreApplication::translate("FileOps", "Bu ad zaten var"));
        return false;
    }
    if (!QFile::rename(info.absoluteFilePath(), target)) {
        emit finished(false, QCoreApplication::translate("FileOps", "Ad değiştirilemedi"));
        return false;
    }

    emit finished(true, QCoreApplication::translate("FileOps", "%1 olarak adlandırıldı").arg(name));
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
    if (!QFileInfo(parent).isDir()) {
        emit finished(false, QCoreApplication::translate("FileOps", "Klasör yok"));
        return false;
    }
    if (pathExists(joinPath(parent, folder))) {
        emit finished(false, QCoreApplication::translate("FileOps", "Bu ad zaten var"));
        return false;
    }
    if (!QDir(parent).mkdir(folder)) {
        emit finished(false, QCoreApplication::translate("FileOps", "Klasör oluşturulamadı"));
        return false;
    }

    emit finished(true, QCoreApplication::translate("FileOps", "%1 oluşturuldu").arg(folder));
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
