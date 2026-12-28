#include "netmounts.h"

#include "serverstore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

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
        && mounted == other.mounted && busy == other.busy && canMount == other.canMount
        && windows == other.windows;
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
    map.insert(QStringLiteral("windows"), windows);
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

QStringList NetMounts::networkMountPoints(const QString &mountInfoPath)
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
        const QString type = fields.at(separator + 1);
        if (type != QLatin1String("fuse.sshfs") && type != QLatin1String("fuse.rclone"))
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
    const QString config = qEnvironmentVariable("XDG_CONFIG_HOME", m_home + QStringLiteral("/.config"));
    m_sharesFile = config + QStringLiteral("/konsolos/shares.json");
    m_shares = loadSmbShares(m_sharesFile);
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
    m_mounts = networkMountPoints(resolvedMountInfoPath());
    rebuild();
}

void NetMounts::refreshTools()
{
    m_sshfsPath = QStandardPaths::findExecutable(QStringLiteral("sshfs"));
    m_fusermountPath = QStandardPaths::findExecutable(QStringLiteral("fusermount3"));

    const QString rclone = QStandardPaths::findExecutable(QStringLiteral("rclone"));

    const bool available = !m_sshfsPath.isEmpty() && !m_fusermountPath.isEmpty();
    if (available != m_available || rclone != m_rclonePath) {
        m_rclonePath = rclone;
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
    for (const SmbShare &share : std::as_const(m_shares)) {
        NetMountEntry item;
        item.windows = true;
        item.alias = share.name;
        item.address = share.address();
        item.canMount = isValidAlias(share.name);
        item.mountPoint = QDir(m_root).filePath(share.name);
        item.mounted = m_mounts.contains(item.mountPoint);
        item.busy = m_busy.contains(share.name);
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
    return isUnderMount(clean, networkMountPoints(resolvedMountInfoPath()));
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

const SmbShare *NetMounts::share(const QString &alias) const
{
    for (const SmbShare &share : m_shares) {
        if (share.name == alias)
            return &share;
    }
    return nullptr;
}

// Empty if `mountPoint` can be used now, otherwise what is in the way.
QString NetMounts::prepareMountPoint(const QString &alias, QString *mountPoint) const
{
    *mountPoint = QDir(m_root).filePath(alias);
    if (!ensureMountDir(*mountPoint))
        return QCoreApplication::translate("NetMounts", "Bağlama klasörü oluşturulamadı");
    const QStringList existing = QDir(*mountPoint).entryList(
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    if (!existing.isEmpty())
        return QCoreApplication::translate("NetMounts", "Klasör boş değil");
    return {};
}

void NetMounts::runMount(QProcess *process, const QString &alias, const QString &mountPoint,
                         const std::function<QString(const QString &)> &errorText)
{
    connect(process, &QProcess::errorOccurred, this,
            [this, process, alias](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        const QString program = QFileInfo(process->program()).fileName();
        process->deleteLater();
        setBusy(alias, false);
        emit mountFinished(alias, false, QString(),
                           QCoreApplication::translate("NetMounts", "%1 başlatılamadı").arg(program));
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, process, alias, mountPoint, errorText](int code, QProcess::ExitStatus status) {
        const QString err = QString::fromUtf8(process->readAllStandardError());
        process->deleteLater();
        setBusy(alias, false);

        if (code == 0 && status == QProcess::NormalExit) {
            refresh();
            emit mountFinished(alias, true, mountPoint, QCoreApplication::translate("NetMounts", "%1 bağlandı").arg(alias));
            return;
        }
        emit mountFinished(alias, false, QString(), errorText(err));
    });
    process->start();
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
    const SmbShare *windows = share(name);
    if (windows ? m_rclonePath.isEmpty() : m_sshfsPath.isEmpty()) {
        emit mountFinished(name, false, QString(),
                           QCoreApplication::translate("NetMounts", "%1 kurulu değil")
                               .arg(windows ? QStringLiteral("rclone") : QStringLiteral("sshfs")));
        return;
    }

    const QString mountPoint = QDir(m_root).filePath(name);
    if (networkMountPoints(resolvedMountInfoPath()).contains(mountPoint)) {
        refresh();
        emit mountFinished(name, true, mountPoint, QCoreApplication::translate("NetMounts", "%1 bağlı").arg(name));
        return;
    }
    if (windows) {
        mountShare(*windows);
        return;
    }

    QString prepared;
    if (const QString problem = prepareMountPoint(name, &prepared); !problem.isEmpty()) {
        emit mountFinished(name, false, QString(), problem);
        return;
    }
    setBusy(name, true);
    auto *process = new QProcess(this);
    process->setProgram(m_sshfsPath);
    process->setArguments({QStringLiteral("-o"), kSshfsOptions, QStringLiteral("--"),
                           name + QLatin1Char(':'), prepared});
    runMount(process, name, prepared, mapSshfsError);
}

// ---------- Shared folders of Windows ----------

// "rclone mount" says yes to anything and fails at the first look into the folder, so the
// share is read once before.
void NetMounts::checkShare(const SmbShare &share, const Checked &done)
{
    const auto check = [this, share, done](const QString &address) {
        const QProcessEnvironment environment = smbEnvironment(share, address);
        auto *process = new QProcess(this);
        process->setProcessEnvironment(environment);
        process->setProcessChannelMode(QProcess::MergedChannels);
        auto *limit = new QTimer(process);
        limit->setSingleShot(true);
        connect(limit, &QTimer::timeout, process, &QProcess::kill);
        connect(process, &QProcess::errorOccurred, this, [process, done](QProcess::ProcessError error) {
            if (error != QProcess::FailedToStart)
                return;
            process->deleteLater();
            done(QCoreApplication::translate("NetMounts", "%1 başlatılamadı").arg(QStringLiteral("rclone")), {});
        });
        connect(process, &QProcess::finished, this, [process, done, environment](int code, QProcess::ExitStatus status) {
            const QString output = QString::fromUtf8(process->readAll());
            process->deleteLater();
            if (status != QProcess::NormalExit)
                done(smbErrorText(QStringLiteral("timeout")), {});
            else
                done(code == 0 ? QString() : smbErrorText(output), environment);
        });
        process->start(m_rclonePath, {QStringLiteral("lsf"), QStringLiteral("--max-depth"), QStringLiteral("1"),
                                      QStringLiteral("--contimeout"), QStringLiteral("6s"), QStringLiteral("--timeout"),
                                      QStringLiteral("15s"), QStringLiteral("--retries"), QStringLiteral("1"),
                                      QStringLiteral("--low-level-retries"), QStringLiteral("1"),
                                      QStringLiteral("share:") + share.path});
        limit->start(25000);
    };

    const auto addressOf = [](const QHostInfo &info) {
        for (const QHostAddress &address : info.addresses()) {
            if (address.protocol() == QAbstractSocket::IPv4Protocol)
                return address.toString();
        }
        return QString();
    };
    QHostInfo::lookupHost(share.host, this, [this, share, done, check, addressOf](const QHostInfo &info) {
        if (const QString address = addressOf(info); !address.isEmpty()) {
            check(address);
            return;
        }
        // Windows answers to its name with ".local" as well.
        if (share.host.contains(QLatin1Char('.'))) {
            done(QCoreApplication::translate("NetMounts", "%1 adında bir bilgisayar bulunamadı").arg(share.host), {});
            return;
        }
        QHostInfo::lookupHost(share.host + QStringLiteral(".local"), this,
                              [share, done, check, addressOf](const QHostInfo &local) {
            if (const QString address = addressOf(local); !address.isEmpty())
                check(address);
            else
                done(QCoreApplication::translate("NetMounts", "%1 adında bir bilgisayar bulunamadı").arg(share.host), {});
        });
    });
}

void NetMounts::mountShare(const SmbShare &share)
{
    setBusy(share.name, true);
    checkShare(share, [this, share](const QString &error, const QProcessEnvironment &environment) {
        QString mountPoint;
        const QString problem = error.isEmpty() ? prepareMountPoint(share.name, &mountPoint) : error;
        if (!problem.isEmpty()) {
            setBusy(share.name, false);
            emit mountFinished(share.name, false, QString(), problem);
            return;
        }
        auto *process = new QProcess(this);
        process->setProcessEnvironment(environment);
        process->setProgram(m_rclonePath);
        // "minimal": a file that is copied is on the other computer when the copy ends, not some
        // seconds later. Only one that is changed in place goes through a local copy.
        process->setArguments({QStringLiteral("mount"), QStringLiteral("share:") + share.path, mountPoint,
                               QStringLiteral("--daemon"), QStringLiteral("--daemon-timeout"), QStringLiteral("20s"),
                               QStringLiteral("--vfs-cache-mode"), QStringLiteral("minimal"),
                               QStringLiteral("--vfs-write-back"), QStringLiteral("0s"),
                               QStringLiteral("--dir-cache-time"), QStringLiteral("5s"),
                               QStringLiteral("--contimeout"), QStringLiteral("8s"),
                               QStringLiteral("--timeout"), QStringLiteral("30s"),
                               QStringLiteral("--low-level-retries"), QStringLiteral("3")});
        runMount(process, share.name, mountPoint, smbErrorText);
    });
}

void NetMounts::setAdding(bool adding)
{
    if (m_adding == adding)
        return;
    m_adding = adding;
    emit addingChanged();
}

void NetMounts::addShare(const QString &address, const QString &user, const QString &password)
{
    if (m_adding)
        return;
    SmbShare share = parseSmbAddress(address);
    if (share.host.isEmpty()) {
        emit shareAdded(false, QString(), QCoreApplication::translate("NetMounts", "Bilgisayarın adını ya da adresini yazın"));
        return;
    }
    if (!windowsAvailable()) {
        emit shareAdded(false, QString(), QCoreApplication::translate("NetMounts", "%1 kurulu değil").arg(QStringLiteral("rclone")));
        return;
    }
    setSmbUser(&share, user);
    setAdding(true);
    if (password.isEmpty()) {
        keepShare(share);
        return;
    }
    // The password goes in through a pipe: arguments can be read by everybody.
    auto *process = new QProcess(this);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        setAdding(false);
        emit shareAdded(false, QString(), QCoreApplication::translate("NetMounts", "%1 başlatılamadı").arg(QStringLiteral("rclone")));
    });
    connect(process, &QProcess::finished, this, [this, process, share](int code, QProcess::ExitStatus) mutable {
        share.secret = QString::fromUtf8(process->readAllStandardOutput()).trimmed();
        process->deleteLater();
        if (code != 0 || share.secret.isEmpty()) {
            setAdding(false);
            emit shareAdded(false, QString(), QCoreApplication::translate("NetMounts", "Bağlanamadı"));
            return;
        }
        keepShare(share);
    });
    process->start(m_rclonePath, {QStringLiteral("obscure"), QStringLiteral("-")});
    process->write(password.toUtf8());
    process->closeWriteChannel();
}

void NetMounts::keepShare(SmbShare share)
{
    checkShare(share, [this, share](const QString &error, const QProcessEnvironment &) mutable {
        setAdding(false);
        if (!error.isEmpty()) {
            emit shareAdded(false, QString(), error);
            return;
        }
        // The same folder with another user or password takes the place of the old one.
        QList<SmbShare> next = m_shares;
        next.removeIf([&share](const SmbShare &old) {
            const bool same = old.host.compare(share.host, Qt::CaseInsensitive) == 0
                && old.path.compare(share.path, Qt::CaseInsensitive) == 0;
            if (same)
                share.name = old.name;
            return same;
        });
        if (share.name.isEmpty()) {
            QStringList taken;
            for (const NetMountEntry &entry : std::as_const(m_entries))
                taken.append(entry.alias);
            share.name = smbName(share, taken);
        }
        next.append(share);
        if (!saveSmbShares(m_sharesFile, next)) {
            emit shareAdded(false, QString(), QCoreApplication::translate("NetMounts", "Ayar dosyası yazılamadı"));
            return;
        }
        m_shares = next;
        rebuild();
        emit shareAdded(true, share.name, QString());
    });
}

void NetMounts::removeShare(const QString &alias)
{
    QList<SmbShare> next = m_shares;
    if (next.removeIf([&alias](const SmbShare &share) { return share.name == alias; }) == 0)
        return;
    if (saveSmbShares(m_sharesFile, next)) {
        m_shares = next;
        rebuild();
    }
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
    if (!networkMountPoints(resolvedMountInfoPath()).contains(mountPoint)) {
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
