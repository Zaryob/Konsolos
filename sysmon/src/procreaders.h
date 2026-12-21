#pragma once

#include <QChar>
#include <QList>
#include <QString>
#include <QtGlobal>

namespace konsolossysmon {

struct CpuTimes {
    quint64 user = 0;
    quint64 nice = 0;
    quint64 system = 0;
    quint64 idle = 0;
    quint64 iowait = 0;
    quint64 irq = 0;
    quint64 softirq = 0;
    quint64 steal = 0;
    quint64 guest = 0;
    quint64 guestNice = 0;

    quint64 total() const;
    quint64 busy() const;
};

double cpuPercent(const CpuTimes &prev, const CpuTimes &now);

struct LoadAvg {
    double one = 0.0;
    double five = 0.0;
    double fifteen = 0.0;
};

struct MemInfo {
    quint64 totalKb = 0;
    quint64 availableKb = 0;
    quint64 cacheKb = 0;
    quint64 swapTotalKb = 0;
    quint64 swapFreeKb = 0;

    quint64 usedKb() const;
    quint64 swapUsedKb() const;
};

struct Battery {
    bool present = false;
    int capacity = -1;
    QString status;
    double powerW = -1.0;
};

struct ProcSample {
    int pid = -1;
    QString name;
    QChar state;
    quint64 cpuTicks = 0;
    quint64 rssBytes = 0;
    int uid = -1;
    QString cmdline;
};

QList<CpuTimes> readCpuTimes(const QString &root = QStringLiteral("/"));
LoadAvg readLoadAvg(const QString &root = QStringLiteral("/"));
MemInfo readMemInfo(const QString &root = QStringLiteral("/"));
double readTemperature(const QString &root = QStringLiteral("/"));
qint64 readCpuFreqKHz(const QString &root = QStringLiteral("/"), int cpu = 0);
int readFanPercent(const QString &root = QStringLiteral("/"));
Battery readBattery(const QString &root = QStringLiteral("/"));
ProcSample readProc(const QString &root, int pid);
double uptimeSeconds(const QString &root = QStringLiteral("/"));
QString kernelRelease(const QString &root = QStringLiteral("/"));

} // namespace konsolossysmon
