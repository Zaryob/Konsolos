#include "processmodel.h"

#include "procreaders.h"

#include <QDir>
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <pwd.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <unistd.h>

namespace konsolossysmon {

namespace {

// Short name for the list: the first argument of an absolute path is shown as a file name.
// Kernel threads have an empty command line and keep the "[name]" form.
QString shortCommand(const QString &name, const QString &command)
{
    const QString line = command.trimmed();
    if (line.isEmpty()) {
        const QString base = name.trimmed();
        if (base.isEmpty())
            return QStringLiteral("-");
        if (base.startsWith(QLatin1Char('[')))
            return base;
        return QLatin1Char('[') + base + QLatin1Char(']');
    }

    QStringList args = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (args.isEmpty())
        return line;
    if (args.first().startsWith(QLatin1Char('/'))) {
        const QString base = args.first().section(QLatin1Char('/'), -1);
        if (!base.isEmpty())
            args.first() = base;
    }
    return args.join(QLatin1Char(' '));
}

} // namespace

ProcessModel::ProcessModel(const QString &rootPath, QObject *parent)
    : QAbstractListModel(parent)
    , m_rootPath(rootPath)
{
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &ProcessModel::refresh);
}

int ProcessModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_rows.size());
}

QVariant ProcessModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};

    const Row &row = m_rows.at(index.row());
    switch (role) {
    case PidRole:
        return row.pid;
    case NameRole:
        return row.name;
    case DisplayRole:
        return row.display;
    case CommandRole:
        return row.command;
    case UserRole:
        return row.user;
    case CpuRole:
        return row.cpu;
    case MemoryBytesRole:
        return QVariant::fromValue<qint64>(row.memoryBytes);
    case MemoryTextRole:
        return memoryText(row.memoryBytes);
    case OwnRole:
        return row.uid >= 0 && row.uid == int(getuid());
    default:
        return {};
    }
}

QHash<int, QByteArray> ProcessModel::roleNames() const
{
    QHash<int, QByteArray> names;
    names.insert(PidRole, QByteArrayLiteral("pid"));
    names.insert(NameRole, QByteArrayLiteral("name"));
    names.insert(DisplayRole, QByteArrayLiteral("display"));
    names.insert(CommandRole, QByteArrayLiteral("command"));
    names.insert(UserRole, QByteArrayLiteral("user"));
    names.insert(CpuRole, QByteArrayLiteral("cpu"));
    names.insert(MemoryBytesRole, QByteArrayLiteral("memoryBytes"));
    names.insert(MemoryTextRole, QByteArrayLiteral("memoryText"));
    names.insert(OwnRole, QByteArrayLiteral("own"));
    return names;
}

void ProcessModel::setSortKey(const QString &key)
{
    if (key != QLatin1String("cpu") && key != QLatin1String("memory")
        && key != QLatin1String("pid") && key != QLatin1String("name")) {
        return;
    }

    if (m_sortKey == key)
        return;

    m_sortKey = key;
    emit sortKeyChanged();
    rebuild();
}

void ProcessModel::setFilter(const QString &filter)
{
    if (m_filter == filter)
        return;

    m_filter = filter;
    emit filterChanged();
    rebuild();
}

void ProcessModel::setActive(bool active)
{
    if (m_active == active)
        return;

    m_active = active;
    if (m_active) {
        refresh();
        m_timer.start();
    } else {
        m_timer.stop();
    }

    emit activeChanged();
}

void ProcessModel::cycleSort()
{
    if (m_sortKey == QLatin1String("cpu"))
        setSortKey(QStringLiteral("memory"));
    else if (m_sortKey == QLatin1String("memory"))
        setSortKey(QStringLiteral("pid"));
    else if (m_sortKey == QLatin1String("pid"))
        setSortKey(QStringLiteral("name"));
    else
        setSortKey(QStringLiteral("cpu"));
}

void ProcessModel::refresh()
{
    qint64 elapsedMs = 0;
    if (m_clock.isValid())
        elapsedMs = m_clock.restart();
    else
        m_clock.start();

    const long hz = sysconf(_SC_CLK_TCK);
    QHash<int, quint64> ticks;
    QList<Row> rows;

    const QDir procDir(QDir(m_rootPath).filePath(QStringLiteral("proc")));
    const QStringList entries =
        procDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);

    for (const QString &entry : entries) {
        bool pidOk = false;
        const int pid = entry.toInt(&pidOk);
        if (!pidOk || pid <= 0)
            continue;

        const ProcSample sample = readProc(m_rootPath, pid);
        if (sample.pid < 0)
            continue;

        Row row;
        row.pid = pid;
        row.name = sample.name;
        row.display = shortCommand(sample.name, sample.cmdline);
        row.command = sample.cmdline;
        row.uid = sample.uid;
        row.memoryBytes = qint64(sample.rssBytes);
        row.ticks = sample.cpuTicks;
        row.user = userName(sample.uid);

        if (elapsedMs > 0 && hz > 0) {
            const auto it = m_prevTicks.constFind(pid);
            if (it != m_prevTicks.constEnd() && sample.cpuTicks >= it.value()) {
                const double capacity = (double(elapsedMs) / 1000.0) * double(hz);
                if (capacity > 0.0)
                    row.cpu = 100.0 * double(sample.cpuTicks - it.value()) / capacity;
            }
        }

        ticks.insert(pid, sample.cpuTicks);
        rows.append(row);
    }

    m_prevTicks = ticks;
    m_allRows = rows;

    if (m_totalCount != int(m_allRows.size())) {
        m_totalCount = int(m_allRows.size());
        emit countChanged();
    }

    rebuild();
}

void ProcessModel::rebuild()
{
    QList<Row> visible;
    visible.reserve(m_allRows.size());
    for (const Row &row : m_allRows) {
        if (matches(row))
            visible.append(row);
    }
    applySort(visible);

    QSet<int> oldIds;
    for (const Row &row : m_rows)
        oldIds.insert(row.pid);

    QSet<int> newIds;
    for (const Row &row : visible)
        newIds.insert(row.pid);

    if (oldIds != newIds) {
        beginResetModel();
        m_rows = visible;
        endResetModel();
    } else {
        m_rows = visible;
        if (!m_rows.isEmpty())
            emit dataChanged(index(0, 0), index(int(m_rows.size()) - 1, 0));
    }
}

void ProcessModel::applySort(QList<Row> &rows) const
{
    if (rows.size() < 2)
        return;

    std::sort(rows.begin(), rows.end(), [this](const Row &a, const Row &b) {
        if (m_sortKey == QLatin1String("memory")) {
            if (a.memoryBytes != b.memoryBytes)
                return a.memoryBytes > b.memoryBytes;
        } else if (m_sortKey == QLatin1String("pid")) {
            if (a.pid != b.pid)
                return a.pid < b.pid;
        } else if (m_sortKey == QLatin1String("name")) {
            const int compare = a.display.compare(b.display, Qt::CaseInsensitive);
            if (compare != 0)
                return compare < 0;
        } else {
            if (a.cpu != b.cpu)
                return a.cpu > b.cpu;
        }
        return a.pid < b.pid;
    });
}

bool ProcessModel::matches(const Row &row) const
{
    if (m_filter.isEmpty())
        return true;
    return row.display.contains(m_filter, Qt::CaseInsensitive)
        || row.name.contains(m_filter, Qt::CaseInsensitive)
        || row.command.contains(m_filter, Qt::CaseInsensitive)
        || row.user.contains(m_filter, Qt::CaseInsensitive)
        || QString::number(row.pid).contains(m_filter, Qt::CaseInsensitive);
}

int ProcessModel::indexOfPid(int pid) const
{
    if (pid < 0)
        return -1;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).pid == pid)
            return i;
    }
    return -1;
}

const ProcessModel::Row *ProcessModel::findRow(int pid) const
{
    for (const Row &row : m_rows) {
        if (row.pid == pid)
            return &row;
    }
    return nullptr;
}

QString ProcessModel::userName(int uid) const
{
    if (uid < 0)
        return QStringLiteral("?");

    const auto it = m_userCache.constFind(uid);
    if (it != m_userCache.constEnd())
        return it.value();

    QString name;
    if (struct passwd *pw = getpwuid(static_cast<uid_t>(uid)))
        name = QString::fromLocal8Bit(pw->pw_name);
    if (name.isEmpty())
        name = QString::number(uid);

    m_userCache.insert(uid, name);
    return name;
}

QString ProcessModel::memoryText(qint64 bytes) const
{
    const double mb = double(bytes) / (1024.0 * 1024.0);
    if (mb >= 1024.0)
        return tr("%1 GB").arg(mb / 1024.0, 0, 'f', 1);
    return tr("%1 MB").arg(qRound64(mb));
}

void ProcessModel::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;
    m_lastError = error;
    emit lastErrorChanged();
}

bool ProcessModel::terminate(int pid)
{
    const Row *row = findRow(pid);
    if (!row) {
        setLastError(tr("İşlem bulunamadı"));
        return false;
    }
    if (row->uid < 0 || row->uid != int(getuid())) {
        setLastError(tr("Bu işlem başka bir kullanıcıya ait"));
        return false;
    }

    if (::kill(pid, SIGTERM) != 0) {
        setLastError(tr("Durdurulamadı: %1")
                         .arg(QString::fromLocal8Bit(std::strerror(errno))));
        return false;
    }

    setLastError(QString());
    return true;
}

bool ProcessModel::kill(int pid)
{
    const Row *row = findRow(pid);
    if (!row) {
        setLastError(tr("İşlem bulunamadı"));
        return false;
    }
    if (row->uid < 0 || row->uid != int(getuid())) {
        setLastError(tr("Bu işlem başka bir kullanıcıya ait"));
        return false;
    }

    if (::kill(pid, SIGKILL) != 0) {
        setLastError(tr("Öldürülemedi: %1")
                         .arg(QString::fromLocal8Bit(std::strerror(errno))));
        return false;
    }

    setLastError(QString());
    return true;
}

bool ProcessModel::renice(int pid, int delta)
{
    const Row *row = findRow(pid);
    if (!row) {
        setLastError(tr("İşlem bulunamadı"));
        return false;
    }
    if (row->uid < 0 || row->uid != int(getuid())) {
        setLastError(tr("Bu işlem başka bir kullanıcıya ait"));
        return false;
    }

    errno = 0;
    const int current = getpriority(PRIO_PROCESS, static_cast<id_t>(pid));
    if (current == -1 && errno != 0) {
        setLastError(tr("Öncelik okunamadı: %1")
                         .arg(QString::fromLocal8Bit(std::strerror(errno))));
        return false;
    }

    const int next = qBound(-20, current + delta, 19);
    if (next != current && setpriority(PRIO_PROCESS, static_cast<id_t>(pid), next) != 0) {
        setLastError(tr("Öncelik değiştirilemedi: %1")
                         .arg(QString::fromLocal8Bit(std::strerror(errno))));
        return false;
    }

    setLastError(QString());
    return true;
}

} // namespace konsolossysmon
