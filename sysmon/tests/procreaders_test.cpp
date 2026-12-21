#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <cmath>
#include <cstdio>
#include <unistd.h>

#include "procreaders.h"

static int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                           \
        }                                                                         \
    } while (false)

static void writeFile(const QString &root, const QString &relative, const QByteArray &data)
{
    const QString path = QDir(root).filePath(relative);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(data);
}

static void writeText(const QString &root, const QString &relative, const QString &text)
{
    writeFile(root, relative, text.toUtf8());
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temporary;
    CHECK(temporary.isValid());
    const QString root = temporary.path();

    writeText(root, QStringLiteral("proc/stat"),
              QStringLiteral("cpu  100 0 50 850 0 0 0 0 0 0\n"
                             "cpu0 25 0 12 212 0 0 0 0 0 0\n"
                             "cpu1 25 0 13 212 0 0 0 0 0 0\n"
                             "cpu2 25 0 12 213 0 0 0 0 0 0\n"
                             "cpu3 25 0 13 213 0 0 0 0 0 0\n"));

    const QList<konsolossysmon::CpuTimes> cpus = konsolossysmon::readCpuTimes(root);
    CHECK(cpus.size() == 5);
    CHECK(cpus.at(0).total() == 1000);
    CHECK(cpus.at(0).busy() == 150);
    CHECK(cpus.at(0).idle == 850);

    konsolossysmon::CpuTimes previous;
    previous.user = 100;
    previous.system = 50;
    previous.idle = 850;

    konsolossysmon::CpuTimes current;
    current.user = 200;
    current.system = 100;
    current.idle = 1700;

    CHECK(std::abs(konsolossysmon::cpuPercent(previous, current) - 15.0) < 1e-9);
    CHECK(konsolossysmon::cpuPercent(current, previous) == 0.0);

    writeText(root, QStringLiteral("proc/loadavg"),
              QStringLiteral("0.41 0.52 0.47 1/143 2214\n"));
    const konsolossysmon::LoadAvg load = konsolossysmon::readLoadAvg(root);
    CHECK(std::abs(load.one - 0.41) < 1e-9);
    CHECK(std::abs(load.five - 0.52) < 1e-9);
    CHECK(std::abs(load.fifteen - 0.47) < 1e-9);

    writeText(root, QStringLiteral("proc/meminfo"),
              QStringLiteral("MemTotal:       3884000 kB\n"
                             "MemAvailable:   3000000 kB\n"
                             "Cached:          200000 kB\n"
                             "Buffers:          10000 kB\n"
                             "SReclaimable:      5000 kB\n"
                             "SwapTotal:       524288 kB\n"
                             "SwapFree:        400000 kB\n"));
    const konsolossysmon::MemInfo memory = konsolossysmon::readMemInfo(root);
    CHECK(memory.totalKb == 3884000);
    CHECK(memory.availableKb == 3000000);
    CHECK(memory.cacheKb == 215000);
    CHECK(memory.usedKb() == 884000);
    CHECK(memory.swapUsedKb() == 124288);

    writeText(root, QStringLiteral("sys/class/thermal/thermal_zone0/temp"),
              QStringLiteral("52800\n"));
    CHECK(std::abs(konsolossysmon::readTemperature(root) - 52.8) < 1e-9);

    writeText(root, QStringLiteral("sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq"),
              QStringLiteral("2400000\n"));
    CHECK(konsolossysmon::readCpuFreqKHz(root, 0) == 2400000);
    CHECK(konsolossysmon::readCpuFreqKHz(root, 7) == -1);

    writeText(root, QStringLiteral("sys/class/hwmon/hwmon0/pwm1"), QStringLiteral("128\n"));
    CHECK(konsolossysmon::readFanPercent(root) == 50);

    const konsolossysmon::Battery missingBattery = konsolossysmon::readBattery(root);
    CHECK(!missingBattery.present);
    CHECK(missingBattery.capacity == -1);

    writeText(root, QStringLiteral("sys/class/power_supply/BAT0/type"),
              QStringLiteral("Battery\n"));
    writeText(root, QStringLiteral("sys/class/power_supply/BAT0/capacity"),
              QStringLiteral("78\n"));
    writeText(root, QStringLiteral("sys/class/power_supply/BAT0/status"),
              QStringLiteral("Discharging\n"));
    writeText(root, QStringLiteral("sys/class/power_supply/BAT0/power_now"),
              QStringLiteral("4100000\n"));

    const konsolossysmon::Battery battery = konsolossysmon::readBattery(root);
    CHECK(battery.present);
    CHECK(battery.capacity == 78);
    CHECK(battery.status == QStringLiteral("Discharging"));
    CHECK(std::abs(battery.powerW - 4.1) < 1e-9);

    writeText(root, QStringLiteral("proc/2214/stat"),
              QStringLiteral("2214 (fbt (scons) firmware_all) R 1 2214 2214 0 -1 4194560 "
                             "100 0 0 0 1200 300 0 0 20 0 1 0 12345 1000000 2500 "
                             "18446744073709551615 0 0 0 0 0 0 0 0 0 0 0 0 17 0 0 0 0 0 0\n"));
    writeText(root, QStringLiteral("proc/2214/status"),
              QStringLiteral("Name:\tfbt\nUid:\t1000\t1000\t1000\t1000\n"));

    QByteArray command;
    command.append("fbt");
    command.append('\0');
    command.append("--target");
    command.append('\0');
    command.append("firmware_all");
    command.append('\0');
    writeFile(root, QStringLiteral("proc/2214/cmdline"), command);

    const konsolossysmon::ProcSample process = konsolossysmon::readProc(root, 2214);
    CHECK(process.pid == 2214);
    CHECK(process.name == QStringLiteral("fbt (scons) firmware_all"));
    CHECK(process.state == QLatin1Char('R'));
    CHECK(process.cpuTicks == 1500);
    CHECK(process.uid == 1000);
    CHECK(process.cmdline == QStringLiteral("fbt --target firmware_all"));
    CHECK(process.rssBytes == quint64(2500) * quint64(sysconf(_SC_PAGESIZE)));

    writeText(root, QStringLiteral("proc/2222/stat"),
              QStringLiteral("2222 (solo) S 1 2222 2222 0 -1 0 0 0 0 0 0 0 0 0 20 0 1 0 "
                             "1 1000 10 0 0 0 0 0 0 0 0 0 0 0 17 0 0 0 0 0 0\n"));
    writeText(root, QStringLiteral("proc/2222/status"),
              QStringLiteral("Uid:\t1000\t1000\t1000\t1000\n"));
    writeFile(root, QStringLiteral("proc/2222/cmdline"), QByteArray());

    const konsolossysmon::ProcSample emptyCommand = konsolossysmon::readProc(root, 2222);
    CHECK(emptyCommand.cmdline == QStringLiteral("[solo]"));

    writeText(root, QStringLiteral("proc/uptime"), QStringLiteral("11520.25 230.10\n"));
    CHECK(std::abs(konsolossysmon::uptimeSeconds(root) - 11520.25) < 1e-9);

    writeText(root, QStringLiteral("proc/sys/kernel/osrelease"),
              QStringLiteral("6.6.51+rpt-rpi-2712\n"));
    CHECK(konsolossysmon::kernelRelease(root) == QStringLiteral("6.6.51+rpt-rpi-2712"));

    if (failures != 0)
        std::fprintf(stderr, "%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
