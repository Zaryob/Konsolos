#include "nmclient.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDebug>
#include <QMetaType>
#include <QVariantMap>

#include <algorithm>
#include <memory>

namespace konsolosnet {

namespace {

const QString kNmService = QStringLiteral("org.freedesktop.NetworkManager");
const QString kNmPath = QStringLiteral("/org/freedesktop/NetworkManager");
const QString kNmIface = QStringLiteral("org.freedesktop.NetworkManager");
const QString kPropsIface = QStringLiteral("org.freedesktop.DBus.Properties");
const QString kDeviceIface = QStringLiteral("org.freedesktop.NetworkManager.Device");
const QString kWirelessIface = QStringLiteral("org.freedesktop.NetworkManager.Device.Wireless");
const QString kApIface = QStringLiteral("org.freedesktop.NetworkManager.AccessPoint");
const QString kIp4Iface = QStringLiteral("org.freedesktop.NetworkManager.IP4Config");
const QString kActiveIface = QStringLiteral("org.freedesktop.NetworkManager.Connection.Active");
const QString kSettingsPath = QStringLiteral("/org/freedesktop/NetworkManager/Settings");
const QString kSettingsIface = QStringLiteral("org.freedesktop.NetworkManager.Settings");
const QString kConnectionIface = QStringLiteral("org.freedesktop.NetworkManager.Settings.Connection");

QDBusMessage methodCall(const QString &path, const QString &iface, const QString &method)
{
    return QDBusMessage::createMethodCall(kNmService, path, iface, method);
}

QDBusMessage getAllCall(const QString &path, const QString &iface)
{
    QDBusMessage msg = methodCall(path, kPropsIface, QStringLiteral("GetAll"));
    msg << iface;
    return msg;
}

QDBusMessage propertyGetCall(const QString &path, const QString &iface, const QString &property)
{
    QDBusMessage msg = methodCall(path, kPropsIface, QStringLiteral("Get"));
    msg << iface << property;
    return msg;
}

QVariant propertyFromReply(const QDBusMessage &msg)
{
    if (msg.type() == QDBusMessage::ErrorMessage || msg.arguments().isEmpty())
        return QVariant();
    return msg.arguments().at(0).value<QDBusVariant>().variant();
}

QVariantMap readDict(const QDBusArgument &arg)
{
    QVariantMap map;
    arg.beginMap();
    while (!arg.atEnd()) {
        arg.beginMapEntry();
        QString key;
        QDBusVariant value;
        arg >> key >> value;
        arg.endMapEntry();
        map.insert(key, value.variant());
    }
    arg.endMap();
    return map;
}

QVariantMap propsFromReply(const QDBusMessage &msg)
{
    if (msg.type() == QDBusMessage::ErrorMessage || msg.arguments().isEmpty())
        return QVariantMap();
    const QDBusArgument arg = msg.arguments().at(0).value<QDBusArgument>();
    return readDict(arg);
}

QList<QVariantMap> dictArray(const QVariant &value)
{
    QList<QVariantMap> out;
    if (!value.isValid())
        return out;
    const QDBusArgument arg = value.value<QDBusArgument>();
    arg.beginArray();
    while (!arg.atEnd())
        out.append(readDict(arg));
    arg.endArray();
    return out;
}

QStringList objectPathsFromReply(const QDBusMessage &msg)
{
    QStringList out;
    if (msg.type() == QDBusMessage::ErrorMessage || msg.arguments().isEmpty())
        return out;
    const QDBusArgument arg = msg.arguments().at(0).value<QDBusArgument>();
    arg.beginArray();
    while (!arg.atEnd()) {
        QDBusObjectPath path;
        arg >> path;
        out.append(path.path());
    }
    arg.endArray();
    return out;
}

void registerSettingsType()
{
    static const QMetaType id = qDBusRegisterMetaType<NmSettings>();
    Q_UNUSED(id)
}

bool sameDevice(const NetDevice &a, const NetDevice &b)
{
    return a.path == b.path && a.iface == b.iface && a.type == b.type && a.state == b.state
        && a.stateText == b.stateText && a.connectionId == b.connectionId
        && a.ip4Address == b.ip4Address && a.gateway == b.gateway && a.dns == b.dns
        && a.mac == b.mac && a.active == b.active;
}

bool sameNetwork(const WifiNetwork &a, const WifiNetwork &b)
{
    return a.ssid == b.ssid && a.strength == b.strength && a.bars == b.bars
        && a.band == b.band && a.security == b.security && a.saved == b.saved
        && a.active == b.active && a.connecting == b.connecting;
}

} // namespace

QString nmErrorText(const QDBusError &error)
{
    const QString name = error.name();
    if (name.contains(QLatin1String("AccessDenied"))
        || name.contains(QLatin1String("polkit"), Qt::CaseInsensitive)
        || name.contains(QLatin1String("Authorization"))) {
        return QCoreApplication::translate("NMClient", "Yetki gerekiyor: ağ ayarlarını değiştirmek için polkit kuralı yok");
    }
    if (name.contains(QLatin1String("Secrets"))
        || name.contains(QLatin1String("ConnectionNotAvailable"))
        || name.contains(QLatin1String("BadSecret"))) {
        return QCoreApplication::translate("NMClient", "Parola yanlış ya da ağa ulaşılamadı");
    }
    const QString text = error.message();
    return text.isEmpty() ? QCoreApplication::translate("NMClient", "İşlem başarısız") : text;
}

QString ssidToString(const QByteArray &raw)
{
    if (raw.isEmpty())
        return QString();
    const int nul = raw.indexOf('\0');
    const QByteArray trimmed = nul >= 0 ? raw.left(nul) : raw;
    return QString::fromUtf8(trimmed);
}

int strengthToBars(int strength)
{
    if (strength >= 75)
        return 4;
    if (strength >= 50)
        return 3;
    if (strength >= 25)
        return 2;
    if (strength >= 10)
        return 1;
    return 0;
}

QString frequencyToBand(uint freqMhz)
{
    if (freqMhz >= 2400 && freqMhz < 2500)
        return QStringLiteral("2,4 GHz");
    if (freqMhz >= 4900 && freqMhz < 5925)
        return QStringLiteral("5 GHz");
    if (freqMhz >= 5925 && freqMhz < 7125)
        return QStringLiteral("6 GHz");
    return QString();
}

QString securityFromFlags(uint flags, uint wpaFlags, uint rsnFlags)
{
    constexpr uint kKeyMgmtPsk = 0x100;
    constexpr uint kKeyMgmt8021x = 0x200;
    constexpr uint kKeyMgmtSae = 0x400;
    constexpr uint kKeyMgmtOwe = 0x800;
    constexpr uint kPrivacy = 0x1;

    if (rsnFlags & (kKeyMgmtSae | kKeyMgmtOwe))
        return QStringLiteral("WPA3");
    if (rsnFlags & (kKeyMgmtPsk | kKeyMgmt8021x))
        return QStringLiteral("WPA2");
    if (rsnFlags != 0)
        return QStringLiteral("WPA2");
    if (wpaFlags != 0)
        return QStringLiteral("WPA");
    if (flags & kPrivacy)
        return QStringLiteral("WEP");
    return QCoreApplication::translate("NMClient", "açık");
}

QString keyMgmtForSecurity(const QString &security)
{
    // Only WPA3 networks need SAE; the others use PSK.
    if (security == QStringLiteral("WPA3"))
        return QStringLiteral("sae");
    return QStringLiteral("wpa-psk");
}

// From "prepare" to "secondaries": NetworkManager works on it, there is no connection yet.
bool netDeviceConnecting(uint state)
{
    return state >= 40 && state <= 90;
}

QString netDeviceStateText(uint state)
{
    if (state == 100)
        return QCoreApplication::translate("NMClient", "bağlı");
    if (netDeviceConnecting(state))
        return QCoreApplication::translate("NMClient", "bağlanıyor");
    if (state == 30 || state == 110)
        return QCoreApplication::translate("NMClient", "bağlı değil");
    if (state == 20)
        return QCoreApplication::translate("NMClient", "kablo takılı değil");
    return QCoreApplication::translate("NMClient", "yok");
}

QString ipv4WithPrefix(const QString &address, uint prefix)
{
    if (address.isEmpty())
        return QString();
    return QStringLiteral("%1/%2").arg(address).arg(prefix);
}

QString deviceTypeName(uint type)
{
    switch (type) {
    case 1:
        return QStringLiteral("ethernet");
    case 2:
        return QStringLiteral("wifi");
    case 5:
        return QStringLiteral("bluetooth");
    case 8:
        return QStringLiteral("modem");
    case 10:
        return QStringLiteral("bond");
    case 11:
        return QStringLiteral("vlan");
    case 13:
        return QStringLiteral("bridge");
    case 14:
        return QStringLiteral("generic");
    case 16:
        return QStringLiteral("tun");
    case 17:
        return QStringLiteral("ip-tunnel");
    case 20:
        return QStringLiteral("veth");
    case 22:
        return QStringLiteral("dummy");
    case 23:
        return QStringLiteral("ppp");
    case 29:
        return QStringLiteral("wireguard");
    case 30:
        return QStringLiteral("wifi-p2p");
    case 31:
        return QStringLiteral("vrf");
    case 32:
        return QStringLiteral("loopback");
    default:
        break;
    }
    return QStringLiteral("other");
}

NMClient::NMClient(QObject *parent)
    : QObject(parent)
{
    registerSettingsType();

    m_timer.setInterval(5000);
    connect(&m_timer, &QTimer::timeout, this, &NMClient::refreshAll);

    m_activationTimer.setInterval(500);
    connect(&m_activationTimer, &QTimer::timeout, this, &NMClient::checkActivation);

    // A connection goes through several states at once; read the lists after the last one.
    m_stateTimer.setSingleShot(true);
    m_stateTimer.setInterval(150);
    connect(&m_stateTimer, &QTimer::timeout, this, [this] {
        if (m_devicesPending || m_wifiRefreshPending)
            m_stateTimer.start();
        else
            refreshAll();
    });

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        qWarning("konsolosnet: no system bus, cannot read the network state");
        return;
    }

    (void)bus.connect(kNmService, kNmPath, kNmIface, QStringLiteral("StateChanged"),
                      QStringLiteral("u"), this, SLOT(onManagerStateChanged(uint)));
    (void)bus.connect(kNmService, kNmPath, kPropsIface, QStringLiteral("PropertiesChanged"),
                      QStringLiteral("sa{sv}as"), this,
                      SLOT(onManagerPropertiesChanged(QString,QVariantMap,QStringList)));
    (void)bus.connect(kNmService, kNmPath, kNmIface, QStringLiteral("DeviceAdded"),
                      QStringLiteral("o"), this, SLOT(onDeviceAppeared(QDBusObjectPath)));
    (void)bus.connect(kNmService, kNmPath, kNmIface, QStringLiteral("DeviceRemoved"),
                      QStringLiteral("o"), this, SLOT(onDeviceVanished(QDBusObjectPath)));
    // Without a path: the state of every device.
    (void)bus.connect(kNmService, QString(), kDeviceIface, QStringLiteral("StateChanged"),
                      this, SLOT(onDeviceStateChanged()));
}

void NMClient::setActive(bool active)
{
    if (m_active == active)
        return;

    m_active = active;
    if (m_active) {
        refreshAll();
        m_timer.start();
    } else {
        m_timer.stop();
        // m_activationTimer goes on: the result of a connection is reported in any case.
    }
}

void NMClient::refreshAll()
{
    refreshDevices();
    refreshWirelessEnabled();
}

void NMClient::onManagerStateChanged(uint state)
{
    Q_UNUSED(state)
    refreshDevices();
}

void NMClient::onManagerPropertiesChanged(const QString &interface, const QVariantMap &changed,
                                          const QStringList &invalidated)
{
    Q_UNUSED(interface)
    Q_UNUSED(invalidated)
    if (changed.contains(QStringLiteral("WirelessEnabled")))
        refreshWirelessEnabled();
}

void NMClient::onDeviceAppeared(const QDBusObjectPath &path)
{
    Q_UNUSED(path)
    refreshDevices();
}

void NMClient::onDeviceVanished(const QDBusObjectPath &path)
{
    Q_UNUSED(path)
    refreshDevices();
}

void NMClient::onDeviceStateChanged()
{
    if (followsWifi() && !m_stateTimer.isActive())
        m_stateTimer.start();
}

void NMClient::refreshWirelessEnabled()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;

    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(propertyGetCall(kNmPath, kNmIface, QStringLiteral("WirelessEnabled"))), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QVariant value = propertyFromReply(inner->reply());
        if (!value.isValid())
            return;
        const bool enabled = value.toBool();
        if (enabled == m_wirelessEnabled)
            return;
        m_wirelessEnabled = enabled;
        emit wirelessEnabledChanged(enabled);
    });
}

void NMClient::setWirelessEnabled(bool enabled)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "Sistem veri yoluna bağlanılamadı"));
        return;
    }

    QDBusMessage msg = methodCall(kNmPath, kPropsIface, QStringLiteral("Set"));
    msg << kNmIface << QStringLiteral("WirelessEnabled") << QVariant::fromValue(QDBusVariant(enabled));

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, enabled](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError()) {
            emit actionFinished(false, nmErrorText(reply.error()));
            return;
        }
        if (m_wirelessEnabled != enabled) {
            m_wirelessEnabled = enabled;
            emit wirelessEnabledChanged(enabled);
        }
        emit actionFinished(true, enabled ? QCoreApplication::translate("NMClient", "Wi-Fi açıldı") : QCoreApplication::translate("NMClient", "Wi-Fi kapatıldı"));
    });
}

void NMClient::refreshDevices()
{
    if (m_devicesPending)
        return;

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;

    m_devicesPending = true;
    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(methodCall(kNmPath, kNmIface, QStringLiteral("GetDevices"))), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QStringList paths = objectPathsFromReply(inner->reply());
        m_buildingDevices.clear();
        m_wifiDevicePath.clear();
        m_pendingDevices = int(paths.size());
        if (m_pendingDevices == 0) {
            finishDevices();
            return;
        }
        for (const QString &path : paths)
            fetchDevice(path);
    });
}

void NMClient::fetchDevice(const QString &path)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(getAllCall(path, kDeviceIface)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, path](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QVariantMap props = propsFromReply(inner->reply());
        if (props.isEmpty()) {
            deviceDone();
            return;
        }

        const QString type = deviceTypeName(props.value(QStringLiteral("DeviceType")).toUInt());
        if (type == QLatin1String("loopback") || type == QLatin1String("wifi-p2p")) {
            deviceDone();
            return;
        }

        NetDevice dev;
        dev.path = path;
        dev.iface = props.value(QStringLiteral("Interface")).toString();
        dev.type = type;
        dev.state = props.value(QStringLiteral("State")).toUInt();
        dev.stateText = netDeviceStateText(dev.state);
        dev.active = (dev.state == 100);
        dev.mac = props.value(QStringLiteral("HwAddress")).toString();

        if (type == QLatin1String("wifi") && m_wifiDevicePath.isEmpty())
            m_wifiDevicePath = path;

        const QString ip4 = props.value(QStringLiteral("Ip4Config")).value<QDBusObjectPath>().path();
        const QString ac = props.value(QStringLiteral("ActiveConnection")).value<QDBusObjectPath>().path();
        finishDevice(dev, ip4, ac);
    });
}

void NMClient::finishDevice(const NetDevice &dev, const QString &ip4Path, const QString &acPath)
{
    if (ip4Path.isEmpty() || ip4Path == QLatin1String("/")) {
        fetchActiveConnection(dev, acPath);
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(getAllCall(ip4Path, kIp4Iface)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, dev, acPath](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        NetDevice copy = dev;
        const QVariantMap props = propsFromReply(inner->reply());
        copy.gateway = props.value(QStringLiteral("Gateway")).toString();

        const QList<QVariantMap> addresses = dictArray(props.value(QStringLiteral("AddressData")));
        if (!addresses.isEmpty()) {
            const QVariantMap first = addresses.first();
            copy.ip4Address = ipv4WithPrefix(first.value(QStringLiteral("address")).toString(),
                                             first.value(QStringLiteral("prefix")).toUInt());
        }

        QStringList dns;
        const QList<QVariantMap> nameservers = dictArray(props.value(QStringLiteral("NameserverData")));
        for (const QVariantMap &ns : nameservers) {
            const QString address = ns.value(QStringLiteral("address")).toString();
            if (!address.isEmpty())
                dns.append(address);
        }
        copy.dns = dns;
        fetchActiveConnection(copy, acPath);
    });
}

void NMClient::fetchActiveConnection(const NetDevice &dev, const QString &acPath)
{
    if (acPath.isEmpty() || acPath == QLatin1String("/")) {
        m_buildingDevices.append(dev);
        deviceDone();
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(getAllCall(acPath, kActiveIface)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, dev](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        NetDevice copy = dev;
        const QVariantMap props = propsFromReply(inner->reply());
        copy.connectionId = props.value(QStringLiteral("Id")).toString();
        m_buildingDevices.append(copy);
        deviceDone();
    });
}

void NMClient::deviceDone()
{
    if (--m_pendingDevices <= 0)
        finishDevices();
}

void NMClient::finishDevices()
{
    m_devicesPending = false;

    std::sort(m_buildingDevices.begin(), m_buildingDevices.end(),
              [](const NetDevice &a, const NetDevice &b) {
        return QString::compare(a.iface, b.iface, Qt::CaseInsensitive) < 0;
    });

    bool changed = m_devices.size() != m_buildingDevices.size();
    if (!changed) {
        for (int i = 0; i < m_devices.size(); ++i) {
            if (!sameDevice(m_devices.at(i), m_buildingDevices.at(i))) {
                changed = true;
                break;
            }
        }
    }

    if (changed) {
        m_devices = m_buildingDevices;
        emit devicesChanged();
    }

    if (followsWifi() && !m_wifiDevicePath.isEmpty())
        refreshWifi();
}

// Also in the background while a network is being connected, so that the home screen does not
// keep saying "connecting" after the user left the network screen.
bool NMClient::followsWifi() const
{
    return m_active || std::any_of(m_networks.cbegin(), m_networks.cend(),
                                   [](const WifiNetwork &net) { return net.connecting; });
}

void NMClient::refreshWifi()
{
    if (!followsWifi() || m_wifiRefreshPending || m_wifiDevicePath.isEmpty())
        return;

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;

    m_wifiRefreshPending = true;
    m_rawAps.clear();
    m_savedProfiles.clear();
    m_activeApPath.clear();

    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(propertyGetCall(m_wifiDevicePath, kWirelessIface,
                                      QStringLiteral("ActiveAccessPoint"))), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QVariant value = propertyFromReply(inner->reply());
        if (value.isValid())
            m_activeApPath = value.value<QDBusObjectPath>().path();
        loadWifiState();
    });
}

// NetworkManager names the access point as soon as it starts to connect. Only the state,
// read after the access point, says whether the connection is there.
void NMClient::loadWifiState()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(propertyGetCall(m_wifiDevicePath, kDeviceIface, QStringLiteral("State"))), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        m_wifiState = propertyFromReply(inner->reply()).toUInt();

        m_wifiStepsLeft = 2;
        loadAccessPoints();
        loadSavedProfiles();
    });
}

void NMClient::loadAccessPoints()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(methodCall(m_wifiDevicePath, kWirelessIface,
                                 QStringLiteral("GetAllAccessPoints"))), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QStringList paths = objectPathsFromReply(inner->reply());
        if (paths.isEmpty()) {
            wifiStepDone();
            return;
        }
        m_pendingAps = int(paths.size());
        for (const QString &path : paths)
            loadAccessPoint(path);
    });
}

void NMClient::loadAccessPoint(const QString &path)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(getAllCall(path, kApIface)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, path](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QVariantMap props = propsFromReply(inner->reply());
        if (!props.isEmpty()) {
            RawAp ap;
            ap.path = path;
            ap.ssid = ssidToString(props.value(QStringLiteral("Ssid")).toByteArray());
            ap.strength = props.value(QStringLiteral("Strength")).toUInt();
            ap.frequency = props.value(QStringLiteral("Frequency")).toUInt();
            ap.security = securityFromFlags(props.value(QStringLiteral("Flags")).toUInt(),
                                            props.value(QStringLiteral("WpaFlags")).toUInt(),
                                            props.value(QStringLiteral("RsnFlags")).toUInt());
            if (!ap.ssid.isEmpty())
                m_rawAps.append(ap);
        }
        if (--m_pendingAps <= 0)
            wifiStepDone();
    });
}

void NMClient::loadSavedProfiles()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(methodCall(kSettingsPath, kSettingsIface, QStringLiteral("ListConnections"))),
        this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QStringList paths = objectPathsFromReply(inner->reply());
        if (paths.isEmpty()) {
            wifiStepDone();
            return;
        }
        m_pendingProfiles = int(paths.size());
        for (const QString &path : paths)
            loadProfile(path);
    });
}

void NMClient::loadProfile(const QString &path)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(methodCall(path, kConnectionIface, QStringLiteral("GetSettings"))), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, path](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QDBusMessage reply = inner->reply();
        if (reply.type() != QDBusMessage::ErrorMessage && !reply.arguments().isEmpty()) {
            const QDBusArgument arg = reply.arguments().at(0).value<QDBusArgument>();
            arg.beginMap();
            while (!arg.atEnd()) {
                arg.beginMapEntry();
                QString group;
                arg >> group;
                const QVariantMap values = readDict(arg);
                arg.endMapEntry();
                if (group != QLatin1String("802-11-wireless"))
                    continue;
                const QString ssid = ssidToString(values.value(QStringLiteral("ssid")).toByteArray());
                // An access point of our own is not a network to connect to.
                if (ssid.isEmpty() || values.value(QStringLiteral("mode")).toString() == QLatin1String("ap"))
                    continue;
                QStringList &paths = m_savedProfiles[ssid];
                if (!paths.contains(path))
                    paths.append(path);
            }
            arg.endMap();
        }
        if (--m_pendingProfiles <= 0)
            wifiStepDone();
    });
}

void NMClient::wifiStepDone()
{
    if (--m_wifiStepsLeft > 0)
        return;
    m_wifiRefreshPending = false;
    rebuildWifi();
}

void NMClient::rebuildWifi()
{
    QString activeSsid;
    if (!m_activeApPath.isEmpty()) {
        for (const RawAp &ap : m_rawAps) {
            if (ap.path == m_activeApPath) {
                activeSsid = ap.ssid;
                break;
            }
        }
    }

    // While this device is the access point, NetworkManager lists it like any other network.
    const bool sharing = std::any_of(m_devices.cbegin(), m_devices.cend(), [this](const NetDevice &dev) {
        return dev.path == m_wifiDevicePath && dev.connectionId == kHotspotId && dev.active;
    });
    const QString hotspot = sharing ? activeSsid : QString();
    if (sharing)
        activeSsid.clear();
    const bool hotspotChanged = hotspot != m_hotspot;
    m_hotspot = hotspot;

    QHash<QString, WifiNetwork> merged;
    for (const RawAp &ap : m_rawAps) {
        if (sharing && ap.path == m_activeApPath)
            continue;
        auto it = merged.find(ap.ssid);
        if (it != merged.end() && it->strength >= int(ap.strength))
            continue;

        WifiNetwork net;
        net.ssid = ap.ssid;
        net.strength = int(ap.strength);
        net.bars = strengthToBars(net.strength);
        net.band = frequencyToBand(ap.frequency);
        net.security = ap.security;
        net.saved = m_savedProfiles.contains(ap.ssid);
        const bool current = !activeSsid.isEmpty() && ap.ssid == activeSsid;
        net.active = current && m_wifiState == 100;
        net.connecting = current && netDeviceConnecting(m_wifiState);
        merged.insert(ap.ssid, net);
    }

    QList<WifiNetwork> list = merged.values();
    std::sort(list.begin(), list.end(), [](const WifiNetwork &a, const WifiNetwork &b) {
        const bool aFirst = a.active || a.connecting;
        const bool bFirst = b.active || b.connecting;
        if (aFirst != bFirst)
            return aFirst;
        if (a.strength != b.strength)
            return a.strength > b.strength;
        return QString::compare(a.ssid, b.ssid, Qt::CaseInsensitive) < 0;
    });

    bool changed = m_networks.size() != list.size();
    if (!changed) {
        for (int i = 0; i < list.size(); ++i) {
            if (!sameNetwork(m_networks.at(i), list.at(i))) {
                changed = true;
                break;
            }
        }
    }
    if (!changed && !hotspotChanged)
        return;

    m_networks = list;
    emit networksChanged();
}

void NMClient::requestScan()
{
    if (m_wifiDevicePath.isEmpty()) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "Wi-Fi aygıtı bulunamadı"));
        return;
    }
    if (m_scanning)
        return;

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "Sistem veri yoluna bağlanılamadı"));
        return;
    }

    m_scanning = true;
    emit scanningChanged(true);

    QDBusMessage msg = methodCall(m_wifiDevicePath, kWirelessIface, QStringLiteral("RequestScan"));
    msg << QVariant::fromValue(QVariantMap());

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError())
            emit actionFinished(false, nmErrorText(reply.error()));

        QTimer::singleShot(3000, this, [this] {
            m_scanning = false;
            emit scanningChanged(false);
            refreshWifi();
        });
    });
}

QString NMClient::securityOfSsid(const QString &ssid) const
{
    for (const RawAp &ap : m_rawAps) {
        if (ap.ssid == ssid)
            return ap.security;
    }
    return QString();
}

void NMClient::connectTo(const QString &ssid, const QString &password, bool autoConnect)
{
    if (m_wifiDevicePath.isEmpty()) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "Wi-Fi aygıtı bulunamadı"));
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "Sistem veri yoluna bağlanılamadı"));
        return;
    }

    const QStringList profiles = m_savedProfiles.value(ssid);
    const bool haveSaved = !profiles.isEmpty();
    // With a password, always create a new profile; delete an older saved one afterwards.
    const bool createNew = !password.isEmpty() || !haveSaved;

    m_createdProfilePath.clear();
    m_cleanupProfiles.clear();

    QDBusMessage msg;
    if (!createNew) {
        // Activate the saved profile; asks for no password, and an error leaves the profile alone.
        msg = methodCall(kNmPath, kNmIface, QStringLiteral("ActivateConnection"));
        msg << QDBusObjectPath(profiles.first()) << QDBusObjectPath(m_wifiDevicePath)
            << QDBusObjectPath(QStringLiteral("/"));
    } else {
        NmSettings settings;

        QVariantMap connection;
        connection.insert(QStringLiteral("id"), ssid);
        connection.insert(QStringLiteral("type"), QStringLiteral("802-11-wireless"));
        connection.insert(QStringLiteral("autoconnect"), autoConnect);
        settings.insert(QStringLiteral("connection"), connection);

        QVariantMap wifi;
        wifi.insert(QStringLiteral("ssid"), ssid.toUtf8());
        wifi.insert(QStringLiteral("mode"), QStringLiteral("infrastructure"));
        settings.insert(QStringLiteral("802-11-wireless"), wifi);

        if (!password.isEmpty()) {
            QVariantMap security;
            security.insert(QStringLiteral("key-mgmt"),
                            keyMgmtForSecurity(securityOfSsid(ssid)));
            security.insert(QStringLiteral("psk"), password);
            settings.insert(QStringLiteral("802-11-wireless-security"), security);
        }

        msg = methodCall(kNmPath, kNmIface, QStringLiteral("AddAndActivateConnection"));
        msg << QVariant::fromValue(settings) << QDBusObjectPath(m_wifiDevicePath)
            << QDBusObjectPath(QStringLiteral("/"));

        if (haveSaved)
            m_cleanupProfiles = profiles;
    }

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, ssid, createNew](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError()) {
            emit actionFinished(false, nmErrorText(reply.error()));
            m_cleanupProfiles.clear();
            m_createdProfilePath.clear();
            refreshAll();
            return;
        }
        // ActivateConnection returns (o active connection),
        // AddAndActivateConnection returns (o connection, o active connection).
        const QList<QVariant> args = inner->reply().arguments();
        if (createNew && !args.isEmpty())
            m_createdProfilePath = args.first().value<QDBusObjectPath>().path();
        beginActivationWatch(ssid, args.isEmpty() ? QString()
                                                  : args.last().value<QDBusObjectPath>().path());
    });
}

void NMClient::beginActivationWatch(const QString &ssid, const QString &path)
{
    m_activationSsid = ssid;
    m_activationPath = path;
    m_activationElapsed = 0;
    m_activationCheckPending = false;
    m_activationTimer.start();
}

void NMClient::checkActivation()
{
    if (m_activationCheckPending)
        return;

    m_activationElapsed += m_activationTimer.interval();
    if (m_activationElapsed > m_activationLimit) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "Bağlantı zaman aşımına uğradı"));
        finishActivation(false);
        return;
    }

    // The state of this activation, not of the device: right after the call the device can
    // still be connected to the network it is leaving.
    QDBusConnection bus = QDBusConnection::systemBus();
    m_activationCheckPending = true;
    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(propertyGetCall(m_activationPath, kActiveIface, QStringLiteral("State"))),
        this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, path = m_activationPath](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        // An answer about an earlier connection that a newer one replaced.
        if (path != m_activationPath || !m_activationTimer.isActive())
            return;
        m_activationCheckPending = false;

        // NetworkManager removes the object when the activation ends.
        const QDBusMessage reply = inner->reply();
        const bool gone = reply.type() == QDBusMessage::ErrorMessage
            && reply.errorName().startsWith(QLatin1String("org.freedesktop.DBus.Error.Unknown"));
        const uint state = propertyFromReply(reply).toUInt();
        if (state == 2) {
            emit actionFinished(true, QCoreApplication::translate("NMClient", "%1 ağına bağlanıldı").arg(m_activationSsid));
            finishActivation(true);
        } else if (gone || state == 4) {
            emit actionFinished(false, QCoreApplication::translate("NMClient", "Parola yanlış ya da ağa ulaşılamadı"));
            finishActivation(false);
        }
    });
}

void NMClient::finishActivation(bool ok)
{
    m_activationTimer.stop();

    if (ok) {
        // The new profile works; delete older profiles, if any.
        const QStringList stale = m_cleanupProfiles;
        m_cleanupProfiles.clear();
        m_createdProfilePath.clear();
        if (stale.isEmpty())
            refreshAll();
        else
            deleteProfilePaths(stale);
        return;
    }

    // Failed: delete only the profile we created and leave the old one alone.
    m_cleanupProfiles.clear();
    const QString created = m_createdProfilePath;
    m_createdProfilePath.clear();
    if (created.isEmpty())
        refreshAll();
    else
        deleteProfilePaths({created});
}

void NMClient::deleteProfilePaths(const QStringList &paths)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected() || paths.isEmpty()) {
        refreshAll();
        return;
    }

    auto remaining = std::make_shared<int>(int(paths.size()));
    for (const QString &path : paths) {
        auto *watcher = new QDBusPendingCallWatcher(
            bus.asyncCall(methodCall(path, kConnectionIface, QStringLiteral("Delete"))), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this,
                [this, remaining](QDBusPendingCallWatcher *inner) {
            inner->deleteLater();
            if (--(*remaining) <= 0)
                refreshAll();
        });
    }
}

void NMClient::forget(const QString &ssid)
{
    QStringList paths;
    const auto it = m_savedProfiles.constFind(ssid);
    if (it != m_savedProfiles.constEnd())
        paths = it.value();

    if (paths.isEmpty()) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "%1 için kayıtlı profil yok").arg(ssid));
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "Sistem veri yoluna bağlanılamadı"));
        return;
    }

    m_pendingForget = int(paths.size());
    m_forgetFailed = false;

    for (const QString &path : paths) {
        auto *watcher = new QDBusPendingCallWatcher(
            bus.asyncCall(methodCall(path, kConnectionIface, QStringLiteral("Delete"))), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this,
                [this, ssid](QDBusPendingCallWatcher *inner) {
            inner->deleteLater();
            QDBusPendingReply<> reply = *inner;
            if (reply.isError())
                m_forgetFailed = true;

            if (--m_pendingForget > 0)
                return;

            if (m_forgetFailed)
                emit actionFinished(false, QCoreApplication::translate("NMClient", "Profil silinemedi"));
            else
                emit actionFinished(true, QCoreApplication::translate("NMClient", "%1 unutuldu").arg(ssid));
            refreshAll();
        });
    }
}

void NMClient::disconnectDevice(const QString &iface)
{
    QString path;
    for (const NetDevice &dev : m_devices) {
        if (dev.iface == iface) {
            path = dev.path;
            break;
        }
    }
    if (path.isEmpty()) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "%1 bulunamadı").arg(iface));
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit actionFinished(false, QCoreApplication::translate("NMClient", "Sistem veri yoluna bağlanılamadı"));
        return;
    }

    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(methodCall(path, kDeviceIface, QStringLiteral("Disconnect"))), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, iface](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError())
            emit actionFinished(false, nmErrorText(reply.error()));
        else
            emit actionFinished(true, QCoreApplication::translate("NMClient", "%1 bağlantısı kesildi").arg(iface));
        refreshAll();
    });
}

} // namespace konsolosnet
