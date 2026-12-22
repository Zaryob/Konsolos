#include "netmounts.h"

#include "serverstore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace konsolosfiles {
namespace {

// Options for sshfs: the ones it does not know are passed on to ssh.
const QString kSshfsOptions =
    QStringLiteral("reconnect,ServerAliveInterval=15,ServerAliveCountMax=3,BatchMode=yes,"
                   "ConnectTimeout=8,StrictHostKeyChecking=yes");

QString formatAddress(const SshEntry &entry)
{
    QString address = entry.hostName.isEmpty() ? entry.alias : entry.hostName;
    if (!entry.user.isEmpty())
        address.prepend(entry.user + QLatin1Char('@'));
    if (entry.port > 0 && entry.port != 22)
        address += QLatin1Char(':') + QString::number(entry.port);
    return address;
}

QString lastStderrLine(const QString &text)
{
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (int i = int(lines.size()) - 1; i >= 0; --i) {
        const QString line = lines.at(i).trimmed();
        if (!line.isEmpty())
            return line;
    }
    return QString();
}

QString mapSshfsError(const QString &text)
{
    const QString lower = text.toLower();
    if (lower.contains(QLatin1String("permission denied"))
        || lower.contains(QLatin1String("no such identity"))
        || lower.contains(QLatin1String("publickey")))
        return QCoreApplication::translate("NetMounts", "Anahtarla giriş gerekli: önce SSH'dan bağlanıp anahtar kurun");
    if (lower.contains(QLatin1String("host key verification failed"))
        || lower.contains(QLatin1String("remote host identification has changed")))
        return QCoreApplication::translate("NetMounts", "Sunucu tanınmıyor: önce SSH uygulamasından bir kez bağlanın");
    if (lower.contains(QLatin1String("timed out")) || lower.contains(QLatin1String("timeout"))
        || lower.contains(QLatin1String("connection refused"))
        || lower.contains(QLatin1String("no route to host"))
        || lower.contains(QLatin1String("network is unreachable"))
        || lower.contains(QLatin1String("could not resolve hostname"))
        || lower.contains(QLatin1String("name or service not known"))
        || lower.contains(QLatin1String("connection closed"))
        || lower.contains(QLatin1String("connection reset")))
        return QCoreApplication::translate("NetMounts", "Sunucuya ulaşılamıyor");

    const QString line = lastStderrLine(text);
    return line.isEmpty() ? QCoreApplication::translate("NetMounts", "Bağlanamadı") : line;
}

QString mapFusermountError(const QString &text)
{
    const QString lower = text.toLower();
    if (lower.contains(QLatin1String("busy")) || lower.contains(QLatin1String("resource")))
        return QCoreApplication::translate("NetMounts", "Klasör kullanımda");

    const QString line = lastStderrLine(text);
    return line.isEmpty() ? QCoreApplication::translate("NetMounts", "Bağlantı kesilemedi") : line;
}

bool isOctalDigit(QChar c)
{
    return c >= QLatin1Char('0') && c <= QLatin1Char('7');
}

bool isAliasChar(QChar c)
{
    const ushort u = c.unicode();
    return (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9')
        || u == '.' || u == '_' || u == '-';
}

} // namespace

bool NetMountEntry::operator==(const NetMountEntry &other) const
{
    return alias == other.alias && address == other.address && mountPoint == other.mountPoint
        && mounted == other.mounted && busy == other.busy && canMount == other.canMount;
}

QVariantMap NetMountEntry::toVariantMap() const
{
    QVariantMap map;
    map.insert(QStringLiteral("alias"), alias);
    map.insert(QStringLiteral("address"), address);
    map.insert(QStringLiteral("mountPoint"), mountPoint);
    map.insert(QStringLiteral("mounted"), mounted);
    map.insert(QStringLiteral("busy"), busy);
    map.insert(QStringLiteral("canMount"), canMount);
    return map;
}

bool NetMounts::isValidAlias(const QString &alias)
{
    if (alias.isEmpty() || alias == QLatin1String(".") || alias == QLatin1String(".."))
        return false;
    if (alias.startsWith(QLatin1Char('-')))
        return false;

    for (const QChar c : alias) {
        if (!isAliasChar(c))
            return false;
    }
    return true;
}

QString NetMounts::decodeMountField(const QString &field)
{
    QString out;
    out.reserve(field.size());
    for (int i = 0; i < field.size(); ++i) {
        const QChar c = field.at(i);
        if (c == QLatin1Char('\\') && i + 3 < field.size()
            && isOctalDigit(field.at(i + 1)) && isOctalDigit(field.at(i + 2))
            && isOctalDigit(field.at(i + 3))) {
            const int value = (field.at(i + 1).unicode() - '0') * 64
                + (field.at(i + 2).unicode() - '0') * 8 + (field.at(i + 3).unicode() - '0');
            out.append(QChar(ushort(value & 0xFF)));
            i += 3;
            continue;
        }
        out.append(c);
    }
    return out;
}

QStringList NetMounts::sshfsMountPoints(const QString &mountInfoPath)
{
    QString path = mountInfoPath;
    if (path.isEmpty())
        path = qEnvironmentVariable("KONSOLOS_FILES_MOUNTINFO").trimmed();
    if (path.isEmpty())
        path = QStringLiteral("/proc/self/mountinfo");

    QStringList out;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return out;

    const QList<QByteArray> lines = file.readAll().split('\n');
    for (const QByteArray &raw : lines) {
        if (raw.isEmpty())
            continue;
        const QStringList fields =
            QString::fromUtf8(raw).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (fields.size() < 7)
            continue;
        const int separator = int(fields.indexOf(QStringLiteral("-")));
        if (separator < 6 || separator + 1 >= fields.size())
            continue;
        if (fields.at(separator + 1) != QLatin1String("fuse.sshfs"))
            continue;

        const QString point = decodeMountField(fields.at(4));
        if (!point.isEmpty() && !out.contains(point))
            out.append(point);
    }
    return out;
}

bool NetMounts::isUnderMount(const QString &path, const QStringList &mountPoints)
{
    if (path.isEmpty())
        return false;
    for (const QString &point : mountPoints) {
        if (point.isEmpty())
            continue;
        if (path == point)
            return true;
        if (path.size() > point.size() && path.startsWith(point)
            && path.at(point.size()) == QLatin1Char('/'))
            return true;
    }
    return false;
}

// ~/Network, or ~/Ağ where an earlier version created it.
static QString mountRootFor(const QString &home)
{
    const QString old = QDir(home).filePath(QStringLiteral("Ağ"));
    return QDir(old).exists() ? old : QDir(home).filePath(QStringLiteral("Network"));
}

NetMounts::NetMounts(QObject *parent)
    : NetMounts(QDir::homePath(), QString(), parent)
{
}

NetMounts::NetMounts(const QString &home, const QString &mountInfoPath, QObject *parent)
    : QObject(parent)
    , m_home(home.isEmpty() ? QDir::homePath() : home)
    , m_root(mountRootFor(m_home))
    , m_mountInfoPath(mountInfoPath)
{
    m_store = new ServerStore(m_home, QString(), this);
    m_store->reload();
    connect(m_store, &ServerStore::changed, this, &NetMounts::refresh);
    refreshTools();
    refresh();
}

NetMounts::~NetMounts() = default;

QVariantList NetMounts::servers() const
{
    QVariantList list;
    list.reserve(m_entries.size());
    for (const NetMountEntry &entry : m_entries)
        list.append(entry.toVariantMap());
    return list;
}

QString NetMounts::resolvedMountInfoPath() const
{
    return m_mountInfoPath;
}

void NetMounts::refresh()
{
    refreshTools();
    m_mounts = sshfsMountPoints(resolvedMountInfoPath());
    rebuild();
}

void NetMounts::refreshTools()
{
    m_sshfsPath = QStandardPaths::findExecutable(QStringLiteral("sshfs"));
    m_fusermountPath = QStandardPaths::findExecutable(QStringLiteral("fusermount3"));

    const bool available = !m_sshfsPath.isEmpty() && !m_fusermountPath.isEmpty();
    if (available != m_available) {
        m_available = available;
        emit availableChanged();
    }
}

void NetMounts::rebuild()
{
    QList<NetMountEntry> list;
    const QList<SshEntry> entries = m_store->entries();
    list.reserve(entries.size());
    for (const SshEntry &entry : entries) {
        NetMountEntry item;
        item.alias = entry.alias;
        item.address = formatAddress(entry);
        item.canMount = isValidAlias(entry.alias);
        if (item.canMount) {
            item.mountPoint = QDir(m_root).filePath(entry.alias);
            item.mounted = m_mounts.contains(item.mountPoint);
        }
        item.busy = m_busy.contains(entry.alias);
        list.append(item);
    }

    if (m_initialized && list == m_entries)
        return;
    m_initialized = true;
    m_entries = list;
    emit serversChanged();
    emit countChanged();
}

void NetMounts::setBusy(const QString &alias, bool busy)
{
    if (busy)
        m_busy.insert(alias);
    else
        m_busy.remove(alias);
    rebuild();
}

QString NetMounts::mountPointFor(const QString &alias) const
{
    return isValidAlias(alias) ? QDir(m_root).filePath(alias) : QString();
}

bool NetMounts::isNetworkPath(const QString &path) const
{
    const QString clean = QDir::cleanPath(path);
    if (clean.isEmpty())
        return false;
    return isUnderMount(clean, sshfsMountPoints(resolvedMountInfoPath()));
}

bool NetMounts::ensureMountDir(const QString &path) const
{
    const QFile::Permissions owner =
        QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner;

    if (!QFileInfo(m_root).isDir()) {
        if (!QDir().mkpath(m_root))
            return false;
        QFile::setPermissions(m_root, owner);
    }
    if (QFileInfo(path).isDir())
        return true;
    if (!QDir().mkdir(path))
        return false;
    QFile::setPermissions(path, owner);
    return true;
}

void NetMounts::mount(const QString &alias)
{
    const QString name = alias.trimmed();
    if (!isValidAlias(name)) {
        emit mountFinished(name, false, QString(), QCoreApplication::translate("NetMounts", "Geçersiz sunucu adı"));
        return;
    }
    if (m_busy.contains(name)) {
        emit mountFinished(name, false, QString(), QCoreApplication::translate("NetMounts", "İşlem sürüyor"));
        return;
    }
    if (m_sshfsPath.isEmpty()) {
        emit mountFinished(name, false, QString(), QCoreApplication::translate("NetMounts", "sshfs kurulu değil"));
        return;
    }

    const QString mountPoint = QDir(m_root).filePath(name);
    if (sshfsMountPoints(resolvedMountInfoPath()).contains(mountPoint)) {
        refresh();
        emit mountFinished(name, true, mountPoint, QCoreApplication::translate("NetMounts", "%1 bağlı").arg(name));
        return;
    }
    if (!ensureMountDir(mountPoint)) {
        emit mountFinished(name, false, QString(), QCoreApplication::translate("NetMounts", "Bağlama klasörü oluşturulamadı"));
        return;
    }

    const QStringList existing = QDir(mountPoint).entryList(
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    if (!existing.isEmpty()) {
        emit mountFinished(name, false, QString(), QCoreApplication::translate("NetMounts", "Klasör boş değil"));
        return;
    }

    setBusy(name, true);
    auto *process = new QProcess(this);
    process->setProgram(m_sshfsPath);
    process->setArguments({QStringLiteral("-o"), kSshfsOptions, QStringLiteral("--"),
                           name + QLatin1Char(':'), mountPoint});

    connect(process, &QProcess::errorOccurred, this,
            [this, process, name](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        setBusy(name, false);
        emit mountFinished(name, false, QString(), QCoreApplication::translate("NetMounts", "sshfs başlatılamadı"));
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, process, name, mountPoint](int code, QProcess::ExitStatus status) {
        const QString err = QString::fromUtf8(process->readAllStandardError());
        process->deleteLater();
        setBusy(name, false);

        if (code == 0 && status == QProcess::NormalExit) {
            refresh();
            emit mountFinished(name, true, mountPoint, QCoreApplication::translate("NetMounts", "%1 bağlandı").arg(name));
            return;
        }
        emit mountFinished(name, false, QString(), mapSshfsError(err));
    });

    process->start();
}

void NetMounts::unmount(const QString &alias)
{
    const QString name = alias.trimmed();
    if (!isValidAlias(name)) {
        emit unmountFinished(name, false, QCoreApplication::translate("NetMounts", "Geçersiz sunucu adı"));
        return;
    }
    if (m_busy.contains(name)) {
        emit unmountFinished(name, false, QCoreApplication::translate("NetMounts", "İşlem sürüyor"));
        return;
    }

    const QString mountPoint = QDir(m_root).filePath(name);
    if (!sshfsMountPoints(resolvedMountInfoPath()).contains(mountPoint)) {
        refresh();
        emit unmountFinished(name, true, QCoreApplication::translate("NetMounts", "Bağlantı kesildi"));
        return;
    }
    if (m_fusermountPath.isEmpty()) {
        emit unmountFinished(name, false, QCoreApplication::translate("NetMounts", "fusermount3 kurulu değil"));
        return;
    }

    setBusy(name, true);
    auto *process = new QProcess(this);
    process->setProgram(m_fusermountPath);
    process->setArguments({QStringLiteral("-u"), QStringLiteral("--"), mountPoint});

    connect(process, &QProcess::errorOccurred, this,
            [this, process, name](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        setBusy(name, false);
        emit unmountFinished(name, false, QCoreApplication::translate("NetMounts", "fusermount3 başlatılamadı"));
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, process, name, mountPoint](int code, QProcess::ExitStatus status) {
        const QString err = QString::fromUtf8(process->readAllStandardError());
        process->deleteLater();
        setBusy(name, false);

        if (code != 0 || status != QProcess::NormalExit) {
            refresh();
            emit unmountFinished(name, false, mapFusermountError(err));
            return;
        }

        // Remove the empty folder; never recursively.
        QDir().rmdir(mountPoint);
        refresh();
        emit unmountFinished(name, true, QCoreApplication::translate("NetMounts", "%1 ayrıldı").arg(name));
    });

    process->start();
}

} // namespace konsolosfiles
