#pragma once

#include <QDBusError>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QHash>
#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

using NmSettings = QMap<QString, QVariantMap>;
Q_DECLARE_METATYPE(NmSettings)

namespace konsolosnet {

struct NetDevice {
    QString path;
    QString iface;
    QString type;
    uint state = 0;
    QString stateText;
    QString connectionId;
    QString ip4Address;
    QString gateway;
    QStringList dns;
    QString mac;
    bool active = false;
};

struct WifiNetwork {
    QString ssid;
    int strength = 0;
    int bars = 0;
    QString band;
    QString security;
    bool saved = false;
    bool active = false;        // connected: the device has finished with this network
    bool connecting = false;    // password, address: on the way to it
};

// The profile of the access point this device can be (hotspot.h). It is not a network to
// connect to.
inline const QString kHotspotId = QStringLiteral("Konsolos hotspot");
inline const QString kHotspotUuid = QStringLiteral("5ffec7cf-69d5-466d-9afe-34a28b44158e");

QString nmErrorText(const QDBusError &error);

// Pure helpers: no D-Bus, unit tested.
QString ssidToString(const QByteArray &raw);
int strengthToBars(int strength);
QString frequencyToBand(uint freqMhz);
QString securityFromFlags(uint flags, uint wpaFlags, uint rsnFlags);
QString keyMgmtForSecurity(const QString &security);
QString netDeviceStateText(uint state);
bool netDeviceConnecting(uint state);
QString ipv4WithPrefix(const QString &address, uint prefix);
QString deviceTypeName(uint type);

class NMClient : public QObject
{
    Q_OBJECT

public:
    explicit NMClient(QObject *parent = nullptr);

    QList<NetDevice> devices() const { return m_devices; }
    QList<WifiNetwork> networks() const { return m_networks; }
    QString wifiDevicePath() const { return m_wifiDevicePath; }
    // Name of the network this device makes itself; empty if it does not.
    QString hotspot() const { return m_hotspot; }
    bool wirelessEnabled() const { return m_wirelessEnabled; }
    bool scanning() const { return m_scanning; }
    bool active() const { return m_active; }

    void setActive(bool active);

    // How long a connection may take before it is given up. NetworkManager ends an attempt
    // itself: 25 s for the password, 45 s for an address. This is only for when it does not.
    static constexpr int kActivationLimitMs = 90000;
    void setActivationLimit(int ms) { m_activationLimit = ms; }

public slots:
    void refreshAll();
    void requestScan();
    void connectTo(const QString &ssid, const QString &password, bool autoConnect);
    void forget(const QString &ssid);
    void disconnectDevice(const QString &iface);
    void setWirelessEnabled(bool enabled);

signals:
    void devicesChanged();
    void networksChanged();
    void wirelessEnabledChanged(bool enabled);
    void scanningChanged(bool scanning);
    void actionFinished(bool ok, const QString &message);

private slots:
    void onManagerStateChanged(uint state);
    void onManagerPropertiesChanged(const QString &interface, const QVariantMap &changed,
                                    const QStringList &invalidated);
    void onDeviceAppeared(const QDBusObjectPath &path);
    void onDeviceVanished(const QDBusObjectPath &path);
    void onDeviceStateChanged();

private:
    struct RawAp {
        QString path;
        QString ssid;
        uint strength = 0;
        uint frequency = 0;
        QString security;
    };

    void refreshDevices();
    void refreshWirelessEnabled();
    void fetchDevice(const QString &path);
    void finishDevice(const NetDevice &dev, const QString &ip4Path, const QString &acPath);
    void fetchActiveConnection(const NetDevice &dev, const QString &acPath);
    void deviceDone();
    void finishDevices();

    bool followsWifi() const;
    void refreshWifi();
    void loadWifiState();
    void loadAccessPoints();
    void loadAccessPoint(const QString &path);
    void loadSavedProfiles();
    void loadProfile(const QString &path);
    void wifiStepDone();
    void rebuildWifi();

    void beginActivationWatch(const QString &ssid, const QString &path);
    void checkActivation();
    void finishActivation(bool ok);
    void deleteProfilePaths(const QStringList &paths);

    QString securityOfSsid(const QString &ssid) const;

    QTimer m_timer;
    QTimer m_activationTimer;
    QTimer m_stateTimer;

    QList<NetDevice> m_devices;
    QList<NetDevice> m_buildingDevices;
    QList<WifiNetwork> m_networks;
    QString m_hotspot;
    QList<RawAp> m_rawAps;
    QHash<QString, QStringList> m_savedProfiles;

    QString m_wifiDevicePath;
    QString m_activeApPath;
    uint m_wifiState = 0;

    int m_pendingDevices = 0;
    int m_pendingAps = 0;
    int m_pendingProfiles = 0;
    int m_pendingForget = 0;
    int m_wifiStepsLeft = 0;

    QString m_activationSsid;
    QString m_activationPath;
    int m_activationElapsed = 0;
    int m_activationLimit = kActivationLimitMs;

    // The profile we created with AddAndActivateConnection.
    QString m_createdProfilePath;
    // Old profiles to delete after a successful connection.
    QStringList m_cleanupProfiles;

    bool m_active = false;
    bool m_devicesPending = false;
    bool m_wifiRefreshPending = false;
    bool m_wirelessEnabled = false;
    bool m_scanning = false;
    bool m_activationCheckPending = false;
    bool m_forgetFailed = false;
};

} // namespace konsolosnet
