#include "systeminfo.h"

#include <QDir>
#include <QFile>
#include <QHostInfo>
#include <QNetworkInterface>
#include <QStorageInfo>
#include <QTextStream>

namespace {

QString readFirstLine(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(f.readLine()).trimmed();
}

} // namespace

SystemInfo::SystemInfo(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(5000);
    connect(&m_timer, &QTimer::timeout, this, &SystemInfo::refresh);
    m_timer.start();
    refresh();
}

void SystemInfo::setInterval(int ms)
{
    if (ms == m_timer.interval())
        return;
    m_timer.setInterval(ms);
    emit intervalChanged();
}

QString SystemInfo::hostName() const
{
    return QHostInfo::localHostName();
}

QString SystemInfo::model() const
{
    // Pi'de "Raspberry Pi 5 Model B Rev 1.0" gibi bir metin döner.
    QFile f(QStringLiteral("/proc/device-tree/model"));
    if (f.open(QIODevice::ReadOnly)) {
        QByteArray raw = f.readAll();
        if (raw.endsWith('\0'))
            raw.chop(1);
        QString s = QString::fromUtf8(raw).trimmed();
        s.remove(QStringLiteral(" Model B"));
        return s;
    }
    return QStringLiteral("Linux");
}

void SystemInfo::refresh()
{
    readBattery();
    readTemp();
    readMemory();
    readDisk();
    readUptime();
    readNetwork();
    emit changed();
}

void SystemInfo::readBattery()
{
    const QDir dir(QStringLiteral("/sys/class/power_supply"));
    const auto entries = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &name : entries) {
        const QString base = dir.filePath(name);
        if (readFirstLine(base + QStringLiteral("/type")) != QLatin1String("Battery"))
            continue;
        bool ok = false;
        const int cap = readFirstLine(base + QStringLiteral("/capacity")).toInt(&ok);
        if (!ok)
            continue;
        m_batteryPercent = qBound(0, cap, 100);
        const QString status = readFirstLine(base + QStringLiteral("/status"));
        m_charging = status == QLatin1String("Charging") || status == QLatin1String("Full");
        return;
    }

    // Yedek yol: "78" ya da "78 charging" içeren düz metin dosyası.
    const QString file = qEnvironmentVariable("KONSOLOS_BATTERY_FILE", QStringLiteral("/run/konsolos/battery"));
    const QString line = readFirstLine(file);
    if (!line.isEmpty()) {
        const QStringList parts = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        bool ok = false;
        const int cap = parts.value(0).toInt(&ok);
        if (ok) {
            m_batteryPercent = qBound(0, cap, 100);
            m_charging = parts.value(1) == QLatin1String("charging");
            return;
        }
    }
    m_batteryPercent = -1;
    m_charging = false;
}

void SystemInfo::readTemp()
{
    bool ok = false;
    const double milli = readFirstLine(QStringLiteral("/sys/class/thermal/thermal_zone0/temp")).toDouble(&ok);
    m_cpuTemp = ok ? milli / 1000.0 : 0;
}

void SystemInfo::readMemory()
{
    QFile f(QStringLiteral("/proc/meminfo"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    qint64 total = 0, available = 0;
    // /proc dosyalarının boyutu 0 görünür: atEnd() hemen true döner, tamamı okunur.
    const QStringList lines = QString::fromLatin1(f.readAll()).split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QStringList p = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (p.size() < 2)
            continue;
        if (p[0] == QLatin1String("MemTotal:"))
            total = p[1].toLongLong();
        else if (p[0] == QLatin1String("MemAvailable:"))
            available = p[1].toLongLong();
    }
    m_ramPercent = total > 0 ? int(100 * (total - available) / total) : 0;
}

void SystemInfo::readDisk()
{
    const QStorageInfo root = QStorageInfo::root();
    const qint64 total = root.bytesTotal();
    const qint64 free = root.bytesAvailable();
    m_diskPercent = total > 0 ? int(100 * (total - free) / total) : 0;
    m_diskFreeGb = free / 1e9;
}

void SystemInfo::readUptime()
{
    const double secs = readFirstLine(QStringLiteral("/proc/uptime")).section(QLatin1Char(' '), 0, 0).toDouble();
    const int total = int(secs);
    const int h = total / 3600;
    const int m = (total % 3600) / 60;
    //: Çalışma süresi, ör. "3 sa 12 dk"
    m_uptimeText = h > 0 ? tr("%1 sa %2 dk").arg(h).arg(m)
                         //: Çalışma süresi (yalnızca dakika), ör. "12 dk"
                         : tr("%1 dk").arg(m);
}

void SystemInfo::readNetwork()
{
    m_networkName.clear();
    m_ipAddress.clear();
    const auto ifaces = QNetworkInterface::allInterfaces();
    // Önce kablosuz (wl*), sonra kablolu (en*/eth*) arayüz tercih edilir.
    for (const QString &prefix : {QStringLiteral("wl"), QStringLiteral("en"), QStringLiteral("eth")}) {
        for (const QNetworkInterface &iface : ifaces) {
            if (!iface.name().startsWith(prefix))
                continue;
            if (!(iface.flags() & QNetworkInterface::IsUp) || !(iface.flags() & QNetworkInterface::IsRunning))
                continue;
            for (const QNetworkAddressEntry &e : iface.addressEntries()) {
                if (e.ip().protocol() == QAbstractSocket::IPv4Protocol) {
                    m_networkName = iface.name();
                    m_ipAddress = e.ip().toString();
                    return;
                }
            }
        }
    }
}
