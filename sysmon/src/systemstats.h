#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include "procreaders.h"

class QProcess;

namespace konsolossysmon {

class SystemStats : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QList<double> cpuUsage READ cpuUsage NOTIFY cpuUsageChanged)
    Q_PROPERTY(double cpuTotal READ cpuTotal NOTIFY cpuTotalChanged)
    Q_PROPERTY(double frequencyGhz READ frequencyGhz NOTIFY frequencyGhzChanged)
    Q_PROPERTY(double load1 READ load1 NOTIFY loadChanged)
    Q_PROPERTY(double load5 READ load5 NOTIFY loadChanged)
    Q_PROPERTY(double load15 READ load15 NOTIFY loadChanged)
    Q_PROPERTY(double temperature READ temperature NOTIFY temperatureChanged)
    Q_PROPERTY(QList<double> temperatureHistory READ temperatureHistory NOTIFY temperatureHistoryChanged)
    Q_PROPERTY(QString throttledText READ throttledText NOTIFY throttledTextChanged)
    // The text depends on the language; decisions use this flag.
    Q_PROPERTY(bool throttled READ throttled NOTIFY throttledTextChanged)
    Q_PROPERTY(int fanPercent READ fanPercent NOTIFY fanPercentChanged)
    Q_PROPERTY(int memoryUsedMb READ memoryUsedMb NOTIFY memoryChanged)
    Q_PROPERTY(int memoryTotalMb READ memoryTotalMb NOTIFY memoryChanged)
    Q_PROPERTY(int memoryCacheMb READ memoryCacheMb NOTIFY memoryChanged)
    Q_PROPERTY(int swapUsedMb READ swapUsedMb NOTIFY memoryChanged)
    Q_PROPERTY(int swapTotalMb READ swapTotalMb NOTIFY memoryChanged)
    Q_PROPERTY(QVariantList storage READ storage NOTIFY storageChanged)
    Q_PROPERTY(bool batteryPresent READ batteryPresent NOTIFY batteryChanged)
    Q_PROPERTY(int batteryPercent READ batteryPercent NOTIFY batteryChanged)
    Q_PROPERTY(QString batteryStatus READ batteryStatus NOTIFY batteryChanged)
    Q_PROPERTY(double batteryPowerW READ batteryPowerW NOTIFY batteryChanged)
    Q_PROPERTY(QString uptimeText READ uptimeText NOTIFY uptimeTextChanged)
    Q_PROPERTY(QString kernelText READ kernelText NOTIFY kernelTextChanged)
    Q_PROPERTY(int pendingUpdates READ pendingUpdates NOTIFY pendingUpdatesChanged)
    Q_PROPERTY(QStringList pendingPackages READ pendingPackages NOTIFY pendingPackagesChanged)
    Q_PROPERTY(QString lastCheckText READ lastCheckText NOTIFY lastCheckTextChanged)

public:
    explicit SystemStats(QObject *parent = nullptr);

    bool active() const { return m_active; }
    void setActive(bool active);

    QList<double> cpuUsage() const { return m_cpuUsage; }
    double cpuTotal() const { return m_cpuTotal; }
    double frequencyGhz() const { return m_frequencyGhz; }
    double load1() const { return m_load1; }
    double load5() const { return m_load5; }
    double load15() const { return m_load15; }
    double temperature() const { return m_temperature; }
    QList<double> temperatureHistory() const { return m_temperatureHistory; }
    QString throttledText() const { return m_throttledText; }
    bool throttled() const { return m_throttled; }
    int fanPercent() const { return m_fanPercent; }
    int memoryUsedMb() const { return m_memoryUsedMb; }
    int memoryTotalMb() const { return m_memoryTotalMb; }
    int memoryCacheMb() const { return m_memoryCacheMb; }
    int swapUsedMb() const { return m_swapUsedMb; }
    int swapTotalMb() const { return m_swapTotalMb; }
    QVariantList storage() const { return m_storage; }
    bool batteryPresent() const { return m_batteryPresent; }
    int batteryPercent() const { return m_batteryPercent; }
    QString batteryStatus() const { return m_batteryStatus; }
    double batteryPowerW() const { return m_batteryPowerW; }
    QString uptimeText() const { return m_uptimeText; }
    QString kernelText() const { return m_kernelText; }
    int pendingUpdates() const { return m_pendingUpdates; }
    QStringList pendingPackages() const { return m_pendingPackages; }
    QString lastCheckText() const { return m_lastCheckText; }

    QString rootPath() const { return m_rootPath; }
    void setRootPath(const QString &path);

signals:
    void activeChanged();
    void cpuUsageChanged();
    void cpuTotalChanged();
    void frequencyGhzChanged();
    void loadChanged();
    void temperatureChanged();
    void temperatureHistoryChanged();
    void throttledTextChanged();
    void fanPercentChanged();
    void memoryChanged();
    void storageChanged();
    void batteryChanged();
    void uptimeTextChanged();
    void kernelTextChanged();
    void pendingUpdatesChanged();
    void pendingPackagesChanged();
    void lastCheckTextChanged();

public slots:
    void pollUpdates();

private slots:
    void poll();
    void pollThrottled();

private:
    void refreshStorage();
    void setThrottledText(const QString &text);
    void updateLastCheckText();
    QString decodeThrottled(int bits) const;
    QString formatUptime(qint64 seconds) const;
    QString batteryStatusText(const QString &status) const;

    QString m_rootPath = QStringLiteral("/");
    bool m_active = false;
    int m_tick = 0;

    QTimer m_timer;
    QTimer m_throttleTimer;
    QTimer m_updatesTimer;

    QList<CpuTimes> m_prevCpus;
    QList<double> m_cpuUsage;
    double m_cpuTotal = 0.0;
    double m_frequencyGhz = 0.0;
    double m_load1 = 0.0;
    double m_load5 = 0.0;
    double m_load15 = 0.0;
    double m_temperature = 0.0;
    QList<double> m_temperatureHistory;
    QString m_throttledText;
    bool m_throttled = false;
    int m_fanPercent = -1;
    int m_memoryUsedMb = 0;
    int m_memoryTotalMb = 0;
    int m_memoryCacheMb = 0;
    int m_swapUsedMb = 0;
    int m_swapTotalMb = 0;
    QVariantList m_storage;
    bool m_batteryPresent = false;
    int m_batteryPercent = -1;
    QString m_batteryStatus;
    double m_batteryPowerW = -1.0;
    QString m_uptimeText;
    QString m_kernelText;
    int m_pendingUpdates = -1;
    QStringList m_pendingPackages;
    QString m_lastCheckText;
    QDateTime m_lastCheck;

    QProcess *m_throttleProc = nullptr;
    QProcess *m_updatesProc = nullptr;
};

} // namespace konsolossysmon
