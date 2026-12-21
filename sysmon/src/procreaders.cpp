#include "procreaders.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QStringList>
#include <algorithm>
#include <limits>
#include <unistd.h>

namespace konsolossysmon {

namespace {

QString pathFor(const QString &root, const QString &relative)
{
    return QDir(root).filePath(relative);
}

QString readTextFile(const QString &root, const QString &relative)
{
    QFile file(pathFor(root, relative));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

const QRegularExpression &whitespace()
{
    static const QRegularExpression re(QStringLiteral("\\s+"));
    return re;
}

} // namespace

quint64 CpuTimes::total() const
{
    return user + nice + system + idle + iowait + irq + softirq + steal;
}

quint64 CpuTimes::busy() const
{
    const quint64 all = total();
    const quint64 quiet = idle + iowait;
    return all > quiet ? all - quiet : 0;
}

double cpuPercent(const CpuTimes &prev, const CpuTimes &now)
{
    if (now.total() <= prev.total())
        return 0.0;

    const quint64 totalDelta = now.total() - prev.total();
    const quint64 busyDelta = now.busy() > prev.busy() ? now.busy() - prev.busy() : 0;
    const double percent = 100.0 * double(busyDelta) / double(totalDelta);
    return std::clamp(percent, 0.0, 100.0);
}

QList<CpuTimes> readCpuTimes(const QString &root)
{
    QList<CpuTimes> result;
    const QString text = readTextFile(root, QStringLiteral("proc/stat"));

    for (const QString &rawLine : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString line = rawLine.trimmed();
        if (!line.startsWith(QStringLiteral("cpu")))
            continue;

        int pos = 3;
        while (pos < line.size() && line.at(pos).isDigit())
            ++pos;
        if (pos < line.size() && !line.at(pos).isSpace())
            continue;

        const QStringList fields = line.mid(pos).split(whitespace(), Qt::SkipEmptyParts);
        if (fields.size() < 4)
            continue;

        const auto valueAt = [&fields](int index) -> quint64 {
            return index < fields.size() ? fields.at(index).toULongLong() : 0;
        };

        CpuTimes times;
        times.user = valueAt(0);
        times.nice = valueAt(1);
        times.system = valueAt(2);
        times.idle = valueAt(3);
        times.iowait = valueAt(4);
        times.irq = valueAt(5);
        times.softirq = valueAt(6);
        times.steal = valueAt(7);
        times.guest = valueAt(8);
        times.guestNice = valueAt(9);
        result.append(times);
    }

    return result;
}

LoadAvg readLoadAvg(const QString &root)
{
    LoadAvg load;
    const QStringList fields =
        readTextFile(root, QStringLiteral("proc/loadavg")).split(whitespace(), Qt::SkipEmptyParts);
    if (fields.size() >= 3) {
        load.one = fields.at(0).toDouble();
        load.five = fields.at(1).toDouble();
        load.fifteen = fields.at(2).toDouble();
    }
    return load;
}

MemInfo readMemInfo(const QString &root)
{
    QHash<QString, quint64> values;
    const QString text = readTextFile(root, QStringLiteral("proc/meminfo"));

    for (const QString &rawLine : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString line = rawLine.trimmed();
        const int colon = line.indexOf(QLatin1Char(':'));
        if (colon <= 0)
            continue;

        const QString key = line.left(colon).trimmed();
        const QStringList fields = line.mid(colon + 1).split(whitespace(), Qt::SkipEmptyParts);
        if (!fields.isEmpty())
            values.insert(key, fields.first().toULongLong());
    }

    MemInfo info;
    info.totalKb = values.value(QStringLiteral("MemTotal"));
    info.availableKb = values.value(QStringLiteral("MemAvailable"));
    info.cacheKb = values.value(QStringLiteral("Cached"))
        + values.value(QStringLiteral("Buffers"))
        + values.value(QStringLiteral("SReclaimable"));
    info.swapTotalKb = values.value(QStringLiteral("SwapTotal"));
    info.swapFreeKb = values.value(QStringLiteral("SwapFree"));
    return info;
}

quint64 MemInfo::usedKb() const
{
    return totalKb > availableKb ? totalKb - availableKb : 0;
}

quint64 MemInfo::swapUsedKb() const
{
    return swapTotalKb > swapFreeKb ? swapTotalKb - swapFreeKb : 0;
}

double readTemperature(const QString &root)
{
    const QString text =
        readTextFile(root, QStringLiteral("sys/class/thermal/thermal_zone0/temp")).trimmed();
    bool ok = false;
    double value = text.toDouble(&ok);
    if (!ok)
        return std::numeric_limits<double>::quiet_NaN();

    if (value > 200.0)
        value /= 1000.0;
    return value;
}

qint64 readCpuFreqKHz(const QString &root, int cpu)
{
    if (cpu < 0)
        return -1;

    const QString relative =
        QStringLiteral("sys/devices/system/cpu/cpu%1/cpufreq/scaling_cur_freq").arg(cpu);
    const QString text = readTextFile(root, relative).trimmed();
    bool ok = false;
    const qint64 value = text.toLongLong(&ok);
    return ok && value > 0 ? value : -1;
}

int readFanPercent(const QString &root)
{
    QDir hwmonDir(pathFor(root, QStringLiteral("sys/class/hwmon")));
    if (!hwmonDir.exists())
        return -1;

    const QStringList entries = hwmonDir.entryList(
        QStringList{QStringLiteral("hwmon*")},
        QDir::Dirs | QDir::NoDotAndDotDot,
        QDir::Name);

    for (const QString &entry : entries) {
        const QString relative = QStringLiteral("sys/class/hwmon/%1/pwm1").arg(entry);
        const QString text = readTextFile(root, relative).trimmed();
        bool ok = false;
        const int raw = text.toInt(&ok);
        if (!ok)
            continue;

        const int value = std::clamp(raw, 0, 255);
        return int(qRound(double(value) * 100.0 / 255.0));
    }

    return -1;
}

Battery readBattery(const QString &root)
{
    QDir supplyDir(pathFor(root, QStringLiteral("sys/class/power_supply")));
    if (!supplyDir.exists())
        return {};

    const QStringList entries = supplyDir.entryList(
        QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);

    for (const QString &entry : entries) {
        const QString base = QStringLiteral("sys/class/power_supply/%1").arg(entry);
        const QString type = readTextFile(root, base + QStringLiteral("/type")).trimmed();
        if (type.compare(QStringLiteral("Battery"), Qt::CaseInsensitive) != 0)
            continue;

        Battery battery;
        battery.present = true;

        const QString capacity = readTextFile(root, base + QStringLiteral("/capacity")).trimmed();
        bool capacityOk = false;
        const int capacityValue = capacity.toInt(&capacityOk);
        if (capacityOk)
            battery.capacity = std::clamp(capacityValue, 0, 100);

        battery.status = readTextFile(root, base + QStringLiteral("/status")).trimmed();

        const QString power = readTextFile(root, base + QStringLiteral("/power_now")).trimmed();
        bool powerOk = false;
        const double microWatts = power.toDouble(&powerOk);
        if (powerOk)
            battery.powerW = microWatts / 1000000.0;

        return battery;
    }

    return {};
}

ProcSample readProc(const QString &root, int pid)
{
    ProcSample sample;
    sample.pid = pid;

    const QString stat =
        readTextFile(root, QStringLiteral("proc/%1/stat").arg(pid));
    if (stat.isEmpty()) {
        sample.pid = -1;
        return sample;
    }

    const int open = stat.indexOf(QLatin1Char('('));
    const int close = stat.lastIndexOf(QLatin1Char(')'));
    if (open < 0 || close <= open) {
        sample.pid = -1;
        return sample;
    }

    sample.name = stat.mid(open + 1, close - open - 1);

    const QStringList tokens =
        stat.mid(close + 1).trimmed().split(whitespace(), Qt::SkipEmptyParts);
    if (!tokens.isEmpty() && !tokens.first().isEmpty())
        sample.state = tokens.first().at(0);

    if (tokens.size() > 12) {
        bool utimeOk = false;
        bool stimeOk = false;
        const quint64 utime = tokens.at(11).toULongLong(&utimeOk);
        const quint64 stime = tokens.at(12).toULongLong(&stimeOk);
        if (utimeOk && stimeOk)
            sample.cpuTicks = utime + stime;
    }

    if (tokens.size() > 21) {
        bool rssOk = false;
        const qint64 pages = tokens.at(21).toLongLong(&rssOk);
        if (rssOk && pages > 0) {
            const long pageSize = sysconf(_SC_PAGESIZE);
            sample.rssBytes = quint64(pages) * quint64(pageSize > 0 ? pageSize : 4096);
        }
    }

    const QString status = readTextFile(root, QStringLiteral("proc/%1/status").arg(pid));
    for (const QString &rawLine : status.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        if (!rawLine.startsWith(QStringLiteral("Uid:")))
            continue;

        const QStringList fields =
            rawLine.mid(4).split(whitespace(), Qt::SkipEmptyParts);
        if (!fields.isEmpty()) {
            bool uidOk = false;
            const int uid = fields.first().toInt(&uidOk);
            sample.uid = uidOk ? uid : -1;
        }
        break;
    }

    QFile cmdlineFile(pathFor(root, QStringLiteral("proc/%1/cmdline").arg(pid)));
    if (cmdlineFile.open(QIODevice::ReadOnly)) {
        QStringList args;
        const QByteArray raw = cmdlineFile.readAll();
        for (const QByteArray &part : raw.split('\0')) {
            if (!part.isEmpty())
                args.append(QString::fromLocal8Bit(part));
        }
        sample.cmdline = args.join(QLatin1Char(' '));
    }

    if (sample.cmdline.isEmpty())
        sample.cmdline = QStringLiteral("[%1]").arg(sample.name);

    return sample;
}

double uptimeSeconds(const QString &root)
{
    const QStringList fields =
        readTextFile(root, QStringLiteral("proc/uptime")).split(whitespace(), Qt::SkipEmptyParts);
    return fields.isEmpty() ? 0.0 : fields.first().toDouble();
}

QString kernelRelease(const QString &root)
{
    return readTextFile(root, QStringLiteral("proc/sys/kernel/osrelease")).trimmed();
}

} // namespace konsolossysmon
