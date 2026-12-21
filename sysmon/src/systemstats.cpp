#include "systemstats.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSet>
#include <QStorageInfo>
#include <QSysInfo>
#include <cmath>

namespace konsolossysmon {

namespace {

bool isPseudoFileSystem(const QByteArray &type)
{
    static const QSet<QByteArray> types = {
        QByteArrayLiteral("tmpfs"),
        QByteArrayLiteral("devtmpfs"),
        QByteArrayLiteral("sysfs"),
        QByteArrayLiteral("proc"),
        QByteArrayLiteral("cgroup"),
        QByteArrayLiteral("cgroup2"),
        QByteArrayLiteral("overlay"),
        QByteArrayLiteral("squashfs"),
        QByteArrayLiteral("ramfs"),
        QByteArrayLiteral("debugfs"),
        QByteArrayLiteral("securityfs"),
        QByteArrayLiteral("pstore"),
        QByteArrayLiteral("bpf"),
        QByteArrayLiteral("tracefs"),
        QByteArrayLiteral("configfs"),
        QByteArrayLiteral("fusectl"),
        QByteArrayLiteral("mqueue"),
        QByteArrayLiteral("hugetlbfs"),
        QByteArrayLiteral("autofs"),
        QByteArrayLiteral("nsfs"),
        QByteArrayLiteral("devpts"),
        QByteArrayLiteral("efivarfs"),
        QByteArrayLiteral("rpc_pipefs"),
        QByteArrayLiteral("binfmt_misc")
    };
    return types.contains(type);
}

// Yazılım bölümü ve altındaki bağlama noktaları listede gösterilmez.
bool isFirmwareMount(const QString &mountPoint)
{
    return mountPoint == QLatin1String("/boot")
        || mountPoint.startsWith(QLatin1String("/boot/"));
}

// Türkçe ondalık virgül; basamak gruplaması yok.
QString storageSizeText(qint64 bytes, bool gigabytes)
{
    QLocale locale(QLocale::Turkish);
    locale.setNumberOptions(QLocale::OmitGroupSeparator);

    if (gigabytes)
        return QStringLiteral("%1 GB").arg(
            locale.toString(double(bytes) / (1024.0 * 1024.0 * 1024.0), 'f', 1));
    return QStringLiteral("%1 MB").arg(
        locale.toString(double(bytes) / (1024.0 * 1024.0), 'f', 0));
}

// mountinfo alanlarındaki sekizlik kaçışları çözer (\040 gibi).
bool isOctalDigit(QChar c)
{
    return c >= QLatin1Char('0') && c <= QLatin1Char('7');
}

QString decodeMountField(const QString &field)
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

struct MountInfoEntry {
    QString mountPoint;
    QString fsType;
    QString source;
};

// Kök dizin parametresi testlerde sahte mountinfo okumayı sağlar.
QList<MountInfoEntry> readMountInfo(const QString &rootPath)
{
    QList<MountInfoEntry> out;
    QFile file(QDir(rootPath).filePath(QStringLiteral("proc/self/mountinfo")));
    if (!file.open(QIODevice::ReadOnly))
        return out;

    const QList<QByteArray> lines = file.readAll().split('\n');
    out.reserve(lines.size());
    for (const QByteArray &raw : lines) {
        if (raw.isEmpty())
            continue;
        const QStringList fields =
            QString::fromUtf8(raw).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const int separator = int(fields.indexOf(QStringLiteral("-")));
        if (separator < 6 || separator + 2 >= fields.size())
            continue;

        MountInfoEntry entry;
        entry.mountPoint = decodeMountField(fields.at(4));
        entry.fsType = fields.at(separator + 1);
        entry.source = decodeMountField(fields.at(separator + 2));
        if (entry.mountPoint.isEmpty())
            continue;
        out.append(entry);
    }
    return out;
}

// Ağ dosya sistemleri: statfs çağrısı ölü bağlamada kilitlenebilir.
bool isNetworkFileSystem(const QString &type)
{
    if (type.startsWith(QLatin1String("fuse")))
        return true;
    static const QSet<QString> types = {
        QStringLiteral("nfs"), QStringLiteral("nfs4"), QStringLiteral("cifs"),
        QStringLiteral("smbfs"), QStringLiteral("smb3"), QStringLiteral("9p"),
        QStringLiteral("afs"), QStringLiteral("ceph"), QStringLiteral("glusterfs")
    };
    return types.contains(type);
}

// QStorageInfo yalnızca blok aygıtı üzerindeki dosya sistemleri için kurulur.
bool isBlockDeviceMount(const MountInfoEntry &entry)
{
    if (!entry.source.startsWith(QLatin1String("/dev/")))
        return false;
    if (isNetworkFileSystem(entry.fsType))
        return false;
    if (isPseudoFileSystem(entry.fsType.toLatin1()))
        return false;
    return true;
}

} // namespace

SystemStats::SystemStats(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &SystemStats::poll);

    m_throttleTimer.setInterval(5000);
    connect(&m_throttleTimer, &QTimer::timeout, this, &SystemStats::pollThrottled);

    m_updatesTimer.setInterval(30 * 60 * 1000);
    connect(&m_updatesTimer, &QTimer::timeout, this, &SystemStats::pollUpdates);
}

void SystemStats::setRootPath(const QString &path)
{
    if (m_rootPath == path)
        return;

    m_rootPath = path;
    m_prevCpus.clear();
}

void SystemStats::setActive(bool active)
{
    if (m_active == active)
        return;

    m_active = active;

    if (m_active) {
        m_tick = 0;
        poll();
        m_timer.start();
        m_throttleTimer.start();
        m_updatesTimer.start();
        pollThrottled();
        pollUpdates();
    } else {
        m_timer.stop();
        m_throttleTimer.stop();
        m_updatesTimer.stop();
    }

    emit activeChanged();
}

void SystemStats::poll()
{
    ++m_tick;

    const QList<CpuTimes> cpus = readCpuTimes(m_rootPath);
    if (!cpus.isEmpty()) {
        QList<double> usage;
        if (m_prevCpus.size() == cpus.size()) {
            usage.reserve(cpus.size() - 1);
            for (int i = 1; i < cpus.size(); ++i)
                usage.append(cpuPercent(m_prevCpus.at(i), cpus.at(i)));
            m_cpuTotal = cpuPercent(m_prevCpus.at(0), cpus.at(0));
        } else {
            usage.fill(0.0, cpus.size() - 1);
            m_cpuTotal = 0.0;
        }

        if (m_cpuUsage != usage) {
            m_cpuUsage = usage;
            emit cpuUsageChanged();
        }

        m_prevCpus = cpus;
        emit cpuTotalChanged();
    }

    const qint64 frequencyKhz = readCpuFreqKHz(m_rootPath, 0);
    m_frequencyGhz = frequencyKhz > 0 ? double(frequencyKhz) / 1000000.0 : 0.0;
    emit frequencyGhzChanged();

    const LoadAvg load = readLoadAvg(m_rootPath);
    m_load1 = load.one;
    m_load5 = load.five;
    m_load15 = load.fifteen;
    emit loadChanged();

    m_temperature = readTemperature(m_rootPath);
    emit temperatureChanged();
    if (!std::isnan(m_temperature)) {
        m_temperatureHistory.append(m_temperature);
        while (m_temperatureHistory.size() > 60)
            m_temperatureHistory.removeFirst();
        emit temperatureHistoryChanged();
    }

    m_fanPercent = readFanPercent(m_rootPath);
    emit fanPercentChanged();

    const MemInfo memory = readMemInfo(m_rootPath);
    m_memoryUsedMb = int((memory.usedKb() + 512) / 1024);
    m_memoryTotalMb = int((memory.totalKb + 512) / 1024);
    m_memoryCacheMb = int((memory.cacheKb + 512) / 1024);
    m_swapUsedMb = int((memory.swapUsedKb() + 512) / 1024);
    m_swapTotalMb = int((memory.swapTotalKb + 512) / 1024);
    emit memoryChanged();

    const Battery battery = readBattery(m_rootPath);
    m_batteryPresent = battery.present;
    m_batteryPercent = battery.capacity;
    m_batteryStatus = batteryStatusText(battery.status);
    m_batteryPowerW = battery.powerW;
    emit batteryChanged();

    const QString uptime = formatUptime(qint64(uptimeSeconds(m_rootPath)));
    if (m_uptimeText != uptime) {
        m_uptimeText = uptime;
        emit uptimeTextChanged();
    }

    const QString release = kernelRelease(m_rootPath);
    const QString arch = QSysInfo::currentCpuArchitecture();
    QString kernel = release;
    if (!arch.isEmpty())
        kernel = kernel.isEmpty() ? arch : kernel + QLatin1Char(' ') + arch;
    if (m_kernelText != kernel) {
        m_kernelText = kernel;
        emit kernelTextChanged();
    }

    if (m_tick == 1 || m_tick % 5 == 0)
        refreshStorage();

    updateLastCheckText();
}

void SystemStats::refreshStorage()
{
    QVariantList list;

    // Önce bağlama listesi okunur; ağ bağlamalarına hiç dokunulmaz.
    const QList<MountInfoEntry> mounts = readMountInfo(m_rootPath);
    for (const MountInfoEntry &mount : mounts) {
        if (!isBlockDeviceMount(mount))
            continue;
        if (isFirmwareMount(mount.mountPoint))
            continue;

        const QStorageInfo volume(mount.mountPoint);
        if (!volume.isValid() || !volume.isReady() || volume.isReadOnly())
            continue;
        if (volume.bytesTotal() < qint64(100) * 1024 * 1024)
            continue;

        const QString device = QString::fromLocal8Bit(volume.device().constData());
        QString name;
        if (volume.isRoot() && device.startsWith(QStringLiteral("/dev/mmcblk"))) {
            name = tr("SD kart");
        } else {
            name = volume.displayName();
            if (name.isEmpty())
                name = QFileInfo(device).fileName();
            if (name.isEmpty())
                name = volume.rootPath();
        }

        const qint64 total = volume.bytesTotal();
        const qint64 used = total - volume.bytesFree();
        const double gigabyte = 1024.0 * 1024.0 * 1024.0;
        const bool inGigabytes = total >= qint64(1024) * 1024 * 1024;

        QVariantMap item;
        item.insert(QStringLiteral("name"), name);
        item.insert(QStringLiteral("usedGb"), double(used) / gigabyte);
        item.insert(QStringLiteral("totalGb"), double(total) / gigabyte);
        item.insert(QStringLiteral("usedText"), storageSizeText(used, inGigabytes));
        item.insert(QStringLiteral("totalText"), storageSizeText(total, inGigabytes));
        item.insert(QStringLiteral("percent"),
                    total > 0 ? int((used * 100) / total) : 0);
        list.append(item);
    }

    if (list == m_storage)
        return;

    m_storage = list;
    emit storageChanged();
}

void SystemStats::pollThrottled()
{
    if (m_throttleProc)
        return;

    QProcess *proc = new QProcess(this);
    m_throttleProc = proc;

    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError) {
        if (m_throttleProc == proc)
            m_throttleProc = nullptr;
        setThrottledText(QString());
        proc->deleteLater();
    });

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc](int exitCode, QProcess::ExitStatus status) {
        const QString output = QString::fromLatin1(proc->readAllStandardOutput());
        if (m_throttleProc == proc)
            m_throttleProc = nullptr;
        proc->deleteLater();

        if (status != QProcess::NormalExit || exitCode != 0) {
            setThrottledText(QString());
            return;
        }

        static const QRegularExpression pattern(QStringLiteral("0x([0-9a-fA-F]+)"));
        const QRegularExpressionMatch match = pattern.match(output);
        if (!match.hasMatch()) {
            setThrottledText(QString());
            return;
        }

        bool ok = false;
        const int bits = match.captured(1).toInt(&ok, 16);
        setThrottledText(ok ? decodeThrottled(bits & 0x0f) : QString());
    });

    proc->start(QStringLiteral("vcgencmd"), QStringList{QStringLiteral("get_throttled")});
}

void SystemStats::pollUpdates()
{
    if (m_updatesProc)
        return;

    QProcess *proc = new QProcess(this);
    m_updatesProc = proc;

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    proc->setProcessEnvironment(environment);

    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError) {
        if (m_updatesProc == proc)
            m_updatesProc = nullptr;
        proc->deleteLater();
    });

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc](int exitCode, QProcess::ExitStatus status) {
        const QString output = QString::fromLocal8Bit(proc->readAllStandardOutput());
        if (m_updatesProc == proc)
            m_updatesProc = nullptr;
        proc->deleteLater();

        if (status != QProcess::NormalExit || exitCode != 0)
            return;

        const QStringList lines = output.split(QLatin1Char('\n'));
        int header = -1;
        for (int i = 0; i < lines.size(); ++i) {
            const QString line = lines.at(i).trimmed();
            if (line.startsWith(QStringLiteral("Listing..."))
                || line.startsWith(QStringLiteral("Listeleniyor..."))) {
                header = i;
                break;
            }
        }

        if (header < 0)
            return;

        int count = 0;
        QStringList packages;
        for (int i = header + 1; i < lines.size(); ++i) {
            const QString line = lines.at(i).trimmed();
            if (line.isEmpty())
                continue;
            ++count;
            if (packages.size() < 6) {
                const int slash = line.indexOf(QLatin1Char('/'));
                const QString name = slash > 0
                    ? line.left(slash)
                    : line.section(QLatin1Char(' '), 0, 0);
                if (!name.isEmpty())
                    packages.append(name);
            }
        }

        if (m_pendingUpdates != count) {
            m_pendingUpdates = count;
            emit pendingUpdatesChanged();
        }
        if (m_pendingPackages != packages) {
            m_pendingPackages = packages;
            emit pendingPackagesChanged();
        }
        m_lastCheck = QDateTime::currentDateTime();
        updateLastCheckText();
    });

    proc->start(QStringLiteral("apt"), QStringList{QStringLiteral("list"), QStringLiteral("--upgradable")});
}

void SystemStats::updateLastCheckText()
{
    QString text;
    if (!m_lastCheck.isValid()) {
        text = tr("henüz bakılmadı");
    } else {
        qint64 seconds = m_lastCheck.secsTo(QDateTime::currentDateTime());
        if (seconds < 0)
            seconds = 0;
        if (seconds < 60)
            text = tr("son bakış az önce");
        else if (seconds < 3600)
            text = tr("son bakış %1 dk").arg(seconds / 60);
        else
            text = tr("son bakış %1 sa").arg(seconds / 3600);
    }

    if (m_lastCheckText != text) {
        m_lastCheckText = text;
        emit lastCheckTextChanged();
    }
}

void SystemStats::setThrottledText(const QString &text)
{
    if (m_throttledText == text)
        return;

    m_throttledText = text;
    m_throttled = !text.isEmpty() && text != decodeThrottled(0);
    emit throttledTextChanged();
}

QString SystemStats::decodeThrottled(int bits) const
{
    QStringList parts;
    if (bits & 0x1)
        parts.append(tr("düşük gerilim"));
    if (bits & 0x2)
        parts.append(tr("frekans sınırlı"));
    if (bits & 0x4)
        parts.append(tr("kısılıyor"));
    if (bits & 0x8)
        parts.append(tr("sıcaklık sınırı"));

    if (parts.isEmpty())
        return tr("kısma yok");
    return parts.join(QStringLiteral(", "));
}

QString SystemStats::formatUptime(qint64 seconds) const
{
    if (seconds < 0)
        seconds = 0;

    const qint64 days = seconds / 86400;
    const qint64 hours = (seconds % 86400) / 3600;
    const qint64 minutes = (seconds % 3600) / 60;

    if (days > 0)
        return tr("%1 gün %2 sa").arg(days).arg(hours);
    if (hours > 0)
        return tr("%1 sa %2 dk").arg(hours).arg(minutes);
    return tr("%1 dk").arg(minutes);
}

QString SystemStats::batteryStatusText(const QString &status) const
{
    if (status.compare(QStringLiteral("Charging"), Qt::CaseInsensitive) == 0)
        return tr("şarj oluyor");
    if (status.compare(QStringLiteral("Discharging"), Qt::CaseInsensitive) == 0)
        return tr("deşarj");
    if (status.compare(QStringLiteral("Full"), Qt::CaseInsensitive) == 0)
        return tr("dolu");
    if (status.compare(QStringLiteral("Not charging"), Qt::CaseInsensitive) == 0)
        return tr("şarj yok");
    return status;
}

} // namespace konsolossysmon
