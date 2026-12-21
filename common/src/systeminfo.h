#pragma once

#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// Durum çubuğu ve ana ekran için sistem bilgisi.
// Tüm değerler /proc ve /sys üzerinden okunur, ek paket gerekmez.
//
// Pil: önce /sys/class/power_supply altında "Battery" tipinde bir aygıt aranır.
// PocketTerm35'in pil seviyesini Linux'a nasıl verdiği henüz doğrulanmadı;
// bulunamazsa KONSOLOS_BATTERY_FILE (varsayılan /run/konsolos/battery) dosyasındaki
// yüzde okunur. Bu dosyayı ileride ayrı bir yardımcı servis yazabilir.
class SystemInfo : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int batteryPercent READ batteryPercent NOTIFY changed)
    Q_PROPERTY(bool charging READ charging NOTIFY changed)
    Q_PROPERTY(double cpuTemp READ cpuTemp NOTIFY changed)
    Q_PROPERTY(int ramPercent READ ramPercent NOTIFY changed)
    Q_PROPERTY(int diskPercent READ diskPercent NOTIFY changed)
    Q_PROPERTY(double diskFreeGb READ diskFreeGb NOTIFY changed)
    Q_PROPERTY(QString uptimeText READ uptimeText NOTIFY changed)
    Q_PROPERTY(QString hostName READ hostName CONSTANT)
    Q_PROPERTY(QString networkName READ networkName NOTIFY changed)
    Q_PROPERTY(QString ipAddress READ ipAddress NOTIFY changed)
    Q_PROPERTY(QString model READ model CONSTANT)
    Q_PROPERTY(int interval READ interval WRITE setInterval NOTIFY intervalChanged)

public:
    explicit SystemInfo(QObject *parent = nullptr);

    int batteryPercent() const { return m_batteryPercent; }
    bool charging() const { return m_charging; }
    double cpuTemp() const { return m_cpuTemp; }
    int ramPercent() const { return m_ramPercent; }
    int diskPercent() const { return m_diskPercent; }
    double diskFreeGb() const { return m_diskFreeGb; }
    QString uptimeText() const { return m_uptimeText; }
    QString hostName() const;
    QString networkName() const { return m_networkName; }
    QString ipAddress() const { return m_ipAddress; }
    QString model() const;
    int interval() const { return m_timer.interval(); }
    void setInterval(int ms);

    Q_INVOKABLE void refresh();

signals:
    void changed();
    void intervalChanged();

private:
    void readBattery();
    void readTemp();
    void readMemory();
    void readDisk();
    void readUptime();
    void readNetwork();

    QTimer m_timer;
    int m_batteryPercent = -1;
    bool m_charging = false;
    double m_cpuTemp = 0;
    int m_ramPercent = 0;
    int m_diskPercent = 0;
    double m_diskFreeGb = 0;
    QString m_uptimeText;
    QString m_networkName;
    QString m_ipAddress;
};
