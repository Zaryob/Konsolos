#include "dirmodel.h"
#include "gitguard.h"

#include "netmounts.h"

#include <QCoreApplication>
#include <QCollator>
#include <QDir>
#include <QFile>
#include <QLocale>
#include <QMetaObject>
#include <QMimeDatabase>
#include <QPointer>
#include <QProcess>
#include <QThread>

#include <algorithm>
#include <cmath>

namespace konsolosfiles {
namespace {

QString joinPath(const QString &dir, const QString &name)
{
    if (dir.isEmpty())
        return name;
    if (dir.endsWith(QLatin1Char('/')))
        return dir + name;
    return dir + QLatin1Char('/') + name;
}

QString normalizePath(const QString &path)
{
    QString p = path.trimmed();
    const QString home = QDir::homePath();
    if (p.isEmpty() || p == QLatin1String("~"))
        return home;
    if (p.startsWith(QLatin1String("~/")))
        p = home + p.mid(1);
    p = QDir::cleanPath(p);
    if (p.size() > 1 && p.endsWith(QLatin1Char('/')))
        p.chop(1);
    return p;
}

QString findRepoRoot(const QString &start, QString *gitDir)
{
    QString dir = QFileInfo(start).absoluteFilePath();
    while (!dir.isEmpty()) {
        const QString candidate = joinPath(dir, QStringLiteral(".git"));
        const QFileInfo info(candidate);
        if (info.exists()) {
            *gitDir = QString();
            if (info.isDir()) {
                *gitDir = candidate;
            } else {
                QFile file(candidate);
                if (file.open(QIODevice::ReadOnly)) {
                    const QString line = QString::fromUtf8(file.readLine()).trimmed();
                    if (line.startsWith(QLatin1String("gitdir:"))) {
                        const QString target = line.mid(7).trimmed();
                        *gitDir = QDir(dir).absoluteFilePath(target);
                    }
                }
            }
            return dir;
        }
        const QString parent = QFileInfo(dir).absolutePath();
        if (parent == dir)
            break;
        dir = parent;
    }
    return QString();
}

QString readBranch(const QString &gitDir)
{
    if (gitDir.isEmpty())
        return QString();
    QFile head(joinPath(gitDir, QStringLiteral("HEAD")));
    if (!head.open(QIODevice::ReadOnly))
        return QString();
    const QString line = QString::fromUtf8(head.readLine()).trimmed();
    if (line.startsWith(QLatin1String("ref: "))) {
        const QString ref = line.mid(5);
        const QString prefix = QStringLiteral("refs/heads/");
        if (ref.startsWith(prefix))
            return ref.mid(prefix.size());
        return ref.section(QLatin1Char('/'), -1);
    }
    return line.left(7);
}

// Whether there is a network mount point directly below the path; does not stat.
bool hasDirectMount(const QString &path, const QStringList &mountPoints)
{
    if (path.isEmpty())
        return false;
    for (const QString &point : mountPoints) {
        if (point.isEmpty())
            continue;
        if (QFileInfo(point).absolutePath() == path)
            return true;
    }
    return false;
}

} // namespace

QString formatSizeText(qint64 bytes, bool isDir)
{
    if (isDir || bytes < 0)
        return QStringLiteral("—");
    if (bytes < 1024)
        return QStringLiteral("%1 B").arg(bytes);

    static const char *const units[] = {"KB", "MB", "GB", "TB"};
    double value = double(bytes) / 1024.0;
    int unit = 0;
    while (value >= 1024.0 && unit < 3) {
        value /= 1024.0;
        ++unit;
    }

    const double rounded = std::round(value * 10.0) / 10.0;
    const bool oneDecimal = rounded < 100.0 && std::fabs(rounded - std::round(rounded)) > 0.0499;
    QString number = oneDecimal ? QString::number(rounded, 'f', 1)
                                : QString::number(std::round(rounded), 'f', 0);
    number.replace(QLatin1Char('.'), QLatin1Char(','));
    return number + QLatin1Char(' ') + QLatin1String(units[unit]);
}

QString formatModifiedText(const QDateTime &when, const QDateTime &now)
{
    if (!when.isValid())
        return QString();

    const qint64 secs = when.secsTo(now);
    if (secs < 0)
        return when.toString(QStringLiteral("dd.MM.yyyy"));
    if (secs < 60)
        return QCoreApplication::translate("DirModel", "şimdi");
    if (secs < 3600)
        return QCoreApplication::translate("DirModel", "%1 dk").arg(secs / 60);
    if (secs < 86400)
        return QCoreApplication::translate("DirModel", "%1 sa").arg(secs / 3600);
    if (when.date() == now.date().addDays(-1))
        return QCoreApplication::translate("DirModel", "dün");

    const qint64 days = when.date().daysTo(now.date());
    if (days < 7)
        return QCoreApplication::translate("DirModel", "%1 gün").arg(days);
    if (days < 35)
        return QCoreApplication::translate("DirModel", "%1 hf").arg(days / 7);
    return when.toString(QStringLiteral("dd.MM.yyyy"));
}

QString permissionsText(const QString &path)
{
    const QFile::Permissions p = QFile::permissions(path);
    QString text(9, QLatin1Char('-'));
    if (p & QFileDevice::ReadOwner)
        text[0] = QLatin1Char('r');
    if (p & QFileDevice::WriteOwner)
        text[1] = QLatin1Char('w');
    if (p & QFileDevice::ExeOwner)
        text[2] = QLatin1Char('x');
    if (p & QFileDevice::ReadGroup)
        text[3] = QLatin1Char('r');
    if (p & QFileDevice::WriteGroup)
        text[4] = QLatin1Char('w');
    if (p & QFileDevice::ExeGroup)
        text[5] = QLatin1Char('x');
    if (p & QFileDevice::ReadOther)
        text[6] = QLatin1Char('r');
    if (p & QFileDevice::WriteOther)
        text[7] = QLatin1Char('w');
    if (p & QFileDevice::ExeOther)
        text[8] = QLatin1Char('x');
    return text;
}

QHash<QString, QString> parseGitPorcelainZ(const QByteArray &raw)
{
    QHash<QString, QString> out;
    if (raw.isEmpty())
        return out;

    const auto letter = [](char c) -> QString {
        switch (c) {
        case 'R':
            return QStringLiteral("R");
        case 'C':
            return QStringLiteral("R");
        case 'A':
            return QStringLiteral("A");
        case 'D':
            return QStringLiteral("D");
        case 'M':
        case 'T':
        case 'U':
            return QStringLiteral("M");
        default:
            return QString();
        }
    };

    const QList<QByteArray> records = raw.split('\0');
    for (int i = 0; i < records.size(); ++i) {
        const QByteArray record = records.at(i);
        if (record.size() < 4)
            continue;
        const char x = record.at(0);
        const char y = record.at(1);
        if (x == '!' && y == '!')
            continue;

        QString status;
        if (x == '?' && y == '?')
            status = QStringLiteral("?");
        else {
            status = letter(x);
            if (status.isEmpty())
                status = letter(y);
            if (status.isEmpty())
                status = QStringLiteral("M");
        }

        out.insert(QString::fromUtf8(record.mid(3)), status);
        if (x == 'R' || x == 'C')
            ++i;
    }
    return out;
}

DirModel::DirModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(200);
    connect(&m_debounce, &QTimer::timeout, this, &DirModel::refresh);

    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this,
            [this](const QString &) { m_debounce.start(); });

    m_path = normalizePath(QString());
    reload();
    startGitStatus();
    updateWatcher();
}

DirModel::~DirModel()
{
    ++m_generation;
    if (m_git) {
        m_git->disconnect(this);
        m_git->kill();
        m_git->waitForFinished(200);
    }
}

QList<DirModel::Entry> DirModel::readEntries(const QString &path, bool showHidden,
                                             const QStringList &netMounts, bool *ok)
{
    QList<Entry> entries;
    if (ok)
        *ok = false;

    const QFileInfo dirInfo(path);
    if (!dirInfo.isDir())
        return entries;
    if (ok)
        *ok = true;

    QDir dir(path);
    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System;
    if (showHidden)
        filters |= QDir::Hidden;

    QMimeDatabase mime;
    const QFileInfoList infos = dir.entryInfoList(filters);
    entries.reserve(infos.size());
    for (const QFileInfo &info : infos) {
        Entry e;
        e.name = info.fileName();
        if (e.name.isEmpty())
            e.name = info.absoluteFilePath();
        e.path = info.absoluteFilePath();

        // A fuse.sshfs mount point is not stat'ed; a dead mount could hang.
        if (netMounts.contains(e.path)) {
            e.isDir = true;
            e.size = 0;
            e.mime = QStringLiteral("inode/directory");
            entries.append(e);
            continue;
        }

        e.isDir = info.isDir();
        e.isLink = info.isSymLink();
        e.size = e.isDir ? 0 : qMax<qint64>(0, info.size());
        e.modified = info.lastModified();
        e.mime = mime.mimeTypeForFile(info, QMimeDatabase::MatchExtension).name();
        e.permissions = permissionsText(e.path);
        e.owner = info.owner();
        entries.append(e);
    }
    return entries;
}

void DirModel::sortEntries(QList<Entry> &entries, const QString &key)
{
    QCollator collator(QLocale(QLocale::Turkish, QLocale::Turkey));
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);

    std::sort(entries.begin(), entries.end(), [&collator, &key](const Entry &a, const Entry &b) {
        if (a.isDir != b.isDir)
            return a.isDir;
        if (key == QLatin1String("size")) {
            if (a.size != b.size)
                return a.size > b.size;
        } else if (key == QLatin1String("modified")) {
            if (a.modified != b.modified)
                return a.modified > b.modified;
        }
        return collator.compare(a.name, b.name) < 0;
    });
}

int DirModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_entries.size());
}

QVariant DirModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size())
        return QVariant();

    const Entry &e = m_entries.at(index.row());
    switch (role) {
    case NameRole:
        return e.name;
    case PathRole:
        return e.path;
    case IsDirRole:
        return e.isDir;
    case SizeRole:
        return e.size;
    case SizeTextRole:
        return formatSizeText(e.size, e.isDir);
    case ModifiedRole:
        return e.modified;
    case ModifiedTextRole:
        return formatModifiedText(e.modified);
    case GitStatusRole:
        return e.gitStatus;
    case MarkedRole:
        return e.marked;
    case MimeRole:
        return e.mime;
    case IsLinkRole:
        return e.isLink;
    case PermissionsRole:
        return e.permissions;
    case OwnerRole:
        return e.owner;
    default:
        break;
    }
    return QVariant();
}

QHash<int, QByteArray> DirModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles.insert(NameRole, "name");
    roles.insert(PathRole, "path");
    roles.insert(IsDirRole, "isDir");
    roles.insert(SizeRole, "size");
    roles.insert(SizeTextRole, "sizeText");
    roles.insert(ModifiedRole, "modified");
    roles.insert(ModifiedTextRole, "modifiedText");
    roles.insert(GitStatusRole, "gitStatus");
    roles.insert(MarkedRole, "marked");
    roles.insert(MimeRole, "mime");
    roles.insert(IsLinkRole, "isLink");
    roles.insert(PermissionsRole, "permissions");
    roles.insert(OwnerRole, "owner");
    return roles;
}

void DirModel::setPath(const QString &path)
{
    const QString normalized = normalizePath(path);
    if (normalized == m_path)
        return;

    m_path = normalized;
    m_gitMap.clear();
    m_repoRoot.clear();
    if (!m_gitBranch.isEmpty()) {
        m_gitBranch.clear();
        emit gitBranchChanged();
    }
    emit pathChanged();
    emit breadcrumbChanged();

    reload();
    startGitStatus();
    updateWatcher();
}

void DirModel::setShowHidden(bool on)
{
    if (m_showHidden == on)
        return;
    m_showHidden = on;
    emit showHiddenChanged();
    refresh();
}

void DirModel::setSortKey(const QString &key)
{
    if (key != QLatin1String("name") && key != QLatin1String("size")
        && key != QLatin1String("modified"))
        return;
    if (m_sortKey == key)
        return;
    m_sortKey = key;
    emit sortKeyChanged();
    refresh();
}

int DirModel::markedCount() const
{
    return int(m_marks.size());
}

qint64 DirModel::markedSize() const
{
    qint64 total = 0;
    for (const QString &path : m_marks) {
        // stat() on a network path can block the UI thread.
        if (NetMounts::isUnderMount(path, m_netMounts))
            continue;
        const QFileInfo info(path);
        if (info.exists() && !info.isDir())
            total += qMax<qint64>(0, info.size());
    }
    return total;
}

QStringList DirModel::breadcrumb() const
{
    QStringList out;
    const QString home = QDir::homePath();
    if (m_path.isEmpty())
        return out;
    if (!home.isEmpty() && m_path == home)
        return {QStringLiteral("~")};

    QString rest;
    if (!home.isEmpty() && m_path.startsWith(home + QLatin1Char('/'))) {
        out.append(QStringLiteral("~"));
        rest = m_path.mid(home.size() + 1);
    } else {
        out.append(QStringLiteral("/"));
        rest = m_path.mid(1);
    }
    const QStringList parts = rest.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString &part : parts)
        out.append(part);
    return out;
}

void DirModel::setCurrentName(const QString &name)
{
    if (m_currentName == name)
        return;
    m_currentName = name;
    emit currentNameChanged();
}

void DirModel::setLoading(bool on)
{
    if (m_loading == on)
        return;
    m_loading = on;
    emit loadingChanged();
}

void DirModel::reload()
{
    ++m_generation;
    m_netMounts = NetMounts::networkMountPoints();
    m_onNetwork = NetMounts::isUnderMount(m_path, m_netMounts);
    // A folder that contains a network mount point is listed asynchronously too.
    const bool containsMount = hasDirectMount(m_path, m_netMounts);

    if (m_onNetwork || containsMount) {
        const quint64 generation = m_generation;
        setLoading(true);
        beginResetModel();
        m_entries.clear();
        endResetModel();
        emit countChanged();
        emit markedChanged();
        startAsyncLoad(generation, m_path, m_showHidden, m_sortKey);
        return;
    }

    setLoading(false);
    bool ok = false;
    QList<Entry> entries = readEntries(m_path, m_showHidden, m_netMounts, &ok);
    sortEntries(entries, m_sortKey);
    applyLoaded(entries, ok);
}

void DirModel::startAsyncLoad(quint64 generation, const QString &path, bool showHidden,
                              const QString &sortKey)
{
    const QStringList netMounts = m_netMounts;
    QPointer<DirModel> guard(this);
    QThread *thread = QThread::create([guard, generation, path, showHidden, sortKey, netMounts]() {
        bool ok = false;
        QList<Entry> entries = readEntries(path, showHidden, netMounts, &ok);
        sortEntries(entries, sortKey);
        if (!guard)
            return;

        DirModel *model = guard.data();
        QMetaObject::invokeMethod(model, [guard, generation, entries, ok]() {
            DirModel *self = guard.data();
            if (!self || self->m_generation != generation)
                return;
            self->setLoading(false);
            self->applyLoaded(entries, ok);
        }, Qt::QueuedConnection);
    });
    thread->setObjectName(QStringLiteral("files-listing"));
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void DirModel::applyLoaded(QList<Entry> entries, bool valid)
{
    if (valid && m_path != QLatin1String("/")) {
        Entry up;
        up.name = QStringLiteral("..");
        up.path = QFileInfo(m_path).absolutePath();
        up.isDir = true;
        entries.prepend(up);
    }

    for (Entry &e : entries)
        e.marked = m_marks.contains(e.path);

    beginResetModel();
    m_entries = entries;
    endResetModel();

    if (!m_currentName.isEmpty() && indexOfName(m_currentName) < 0) {
        m_currentName.clear();
        emit currentNameChanged();
    }

    applyGitStatus();
    emit countChanged();
    emit markedChanged();
}

void DirModel::refresh()
{
    reload();
    startGitStatus();
    updateWatcher();
}

void DirModel::updateWatcher()
{
    const QStringList watched = m_watcher.directories();
    if (!watched.isEmpty())
        m_watcher.removePaths(watched);
    if (m_onNetwork)
        return;
    if (QFileInfo(m_path).isDir())
        m_watcher.addPath(m_path);
}

void DirModel::startGitStatus()
{
    if (m_git) {
        QProcess *old = m_git;
        m_git = nullptr;
        old->disconnect(this);
        old->kill();
        old->deleteLater();
    }

    // No search for .git on network paths.
    if (m_onNetwork) {
        m_repoRoot.clear();
        if (!m_gitMap.isEmpty()) {
            m_gitMap.clear();
            applyGitStatus();
        }
        if (!m_gitBranch.isEmpty()) {
            m_gitBranch.clear();
            emit gitBranchChanged();
        }
        return;
    }

    QString gitDir;
    const QString root = m_path.isEmpty() ? QString() : findRepoRoot(m_path, &gitDir);
    if (root.isEmpty()) {
        m_repoRoot.clear();
        if (!m_gitMap.isEmpty()) {
            m_gitMap.clear();
            applyGitStatus();
        }
        if (!m_gitBranch.isEmpty()) {
            m_gitBranch.clear();
            emit gitBranchChanged();
        }
        return;
    }

    m_repoRoot = root;
    const QString branch = readBranch(gitDir);
    if (branch != m_gitBranch) {
        m_gitBranch = branch;
        emit gitBranchChanged();
    }

    // If the repository's settings could run commands, only the branch name is shown.
    if (!konsolos::gitConfigIsHarmless(gitDir)) {
        if (!m_gitMap.isEmpty()) {
            m_gitMap.clear();
            applyGitStatus();
        }
        return;
    }

    auto *proc = new QProcess(this);
    m_git = proc;
    proc->setWorkingDirectory(root);
    connect(proc, &QProcess::finished, this, [this, proc](int code, QProcess::ExitStatus status) {
        const QByteArray raw = proc->readAllStandardOutput();
        proc->deleteLater();
        if (m_git != proc)
            return;
        m_git = nullptr;
        if (code == 0 && status == QProcess::NormalExit)
            m_gitMap = parseGitPorcelainZ(raw);
        else
            m_gitMap.clear();
        applyGitStatus();
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        proc->deleteLater();
        if (m_git != proc)
            return;
        m_git = nullptr;
        m_gitMap.clear();
        applyGitStatus();
    });
    proc->start(QStringLiteral("git"),
                konsolos::gitSafeOptions()
                    + QStringList{QStringLiteral("status"), QStringLiteral("--porcelain=v1"),
                                  QStringLiteral("-z"), QStringLiteral("--ignored=no"),
                                  QStringLiteral("--ignore-submodules=all")});
}

void DirModel::applyGitStatus()
{
    QHash<QString, QString> byPath;
    QHash<QString, int> dirFlags;

    if (!m_repoRoot.isEmpty() && !m_path.isEmpty() && !m_gitMap.isEmpty()) {
        const QString prefix = QDir(m_repoRoot).relativeFilePath(m_path);
        if (!prefix.startsWith(QLatin1String(".."))) {
            const QString base = (prefix == QLatin1String(".")) ? QString()
                                                                 : prefix + QLatin1Char('/');
            for (auto it = m_gitMap.constBegin(); it != m_gitMap.constEnd(); ++it) {
                if (!it.key().startsWith(base))
                    continue;
                const QString local = it.key().mid(base.size());
                const int slash = local.indexOf(QLatin1Char('/'));
                if (slash < 0) {
                    byPath.insert(joinPath(m_path, local), it.value());
                } else {
                    const QString dirPath = joinPath(m_path, local.left(slash));
                    const int flag = it.value() == QLatin1String("?") ? 1 : 2;
                    dirFlags.insert(dirPath, qMax(dirFlags.value(dirPath), flag));
                }
            }
        }
    }

    for (Entry &e : m_entries) {
        if (e.name == QLatin1String("..")) {
            e.gitStatus.clear();
        } else if (e.isDir) {
            const int flag = dirFlags.value(e.path);
            e.gitStatus = flag == 2 ? QStringLiteral("M")
                         : flag == 1 ? QStringLiteral("?")
                                     : QString();
        } else {
            e.gitStatus = byPath.value(e.path);
        }
    }

    if (!m_entries.isEmpty())
        emit dataChanged(index(0), index(int(m_entries.size()) - 1), {GitStatusRole});
}

void DirModel::mark(int row, bool on)
{
    if (row < 0 || row >= m_entries.size())
        return;
    Entry &e = m_entries[row];
    if (e.name == QLatin1String("..") || e.marked == on)
        return;

    e.marked = on;
    if (on)
        m_marks.insert(e.path);
    else
        m_marks.remove(e.path);

    emit dataChanged(index(row), index(row), {MarkedRole});
    emit markedChanged();
}

void DirModel::toggleMark(int row)
{
    if (row < 0 || row >= m_entries.size())
        return;
    mark(row, !m_entries.at(row).marked);
}

void DirModel::clearMarks()
{
    if (m_marks.isEmpty())
        return;

    m_marks.clear();
    for (int i = 0; i < m_entries.size(); ++i) {
        if (!m_entries[i].marked)
            continue;
        m_entries[i].marked = false;
        emit dataChanged(index(i), index(i), {MarkedRole});
    }
    emit markedChanged();
}

QStringList DirModel::markedPaths() const
{
    QStringList out = m_marks.values();
    out.sort();
    return out;
}

void DirModel::cdUp()
{
    if (m_path.isEmpty() || m_path == QLatin1String("/"))
        return;
    setPath(QFileInfo(m_path).absolutePath());
}

int DirModel::indexOfName(const QString &name) const
{
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).name == name)
            return i;
    }
    return -1;
}

} // namespace konsolosfiles
