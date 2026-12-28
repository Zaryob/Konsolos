#include "networkqmltypes.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QtMath>

namespace konsolosnet::qml {

namespace {

constexpr int kCallTimeoutMs = 800;

QVariant unwrap(QVariant value)
{
    while (value.userType() == qMetaTypeId<QDBusVariant>())
        value = value.value<QDBusVariant>().variant();
    return value;
}

QVariant managerProperty(const QString &path, const QString &interface, const QString &name)
{
    if (path.isEmpty())
        return QVariant();
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.NetworkManager"), path,
        QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    message << interface << name;
    const QDBusMessage reply = QDBusConnection::systemBus().call(message, QDBus::Block, kCallTimeoutMs);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return QVariant();
    return unwrap(reply.arguments().first());
}

bool argumentOf(const QVariant &value, QDBusArgument *out)
{
    if (!value.isValid())
        return false;
    if (value.userType() == qMetaTypeId<QDBusArgument>()) {
        *out = value.value<QDBusArgument>();
        return true;
    }
    return false;
}

QList<QVariantMap> addressEntries(const QVariant &value)
{
    QList<QVariantMap> rows;
    QDBusArgument argument;
    if (!argumentOf(value, &argument))
        return rows;
    if (argument.currentType() != QDBusArgument::ArrayType)
        return rows;
    argument.beginArray();
    while (!argument.atEnd()) {
        QVariantMap entry;
        argument >> entry;
        rows.append(entry);
    }
    argument.endArray();
    return rows;
}

QString formatSpeed(double bits)
{
    if (bits <= 0.0)
        return QString();
    if (bits >= 1000000.0)
        return QCoreApplication::translate("NetTools", "%1 Mb/sn").arg(QString::number(bits / 1000000.0, 'f', 0));
    return QCoreApplication::translate("NetTools", "%1 kb/sn").arg(QString::number(bits / 1000.0, 'f', 0));
}

bool isWifiType(const QString &type)
{
    const QString lower = type.toLower();
    return lower.startsWith(QStringLiteral("wifi")) || lower.startsWith(QStringLiteral("wireless"));
}

} // namespace

HotspotItem::HotspotItem(QObject *parent) : Hotspot(parent)
{
    connect(this, &Hotspot::changed, this, [this] {
        if (running() == m_was)
            return;
        m_was = running();
        emit runningChanged();
    });
}

NetworkState::NetworkState(QObject *parent)
    : QObject(parent)
    , m_client(new NMClient(this))
{
    connect(m_client, &NMClient::devicesChanged, this, [this] {
        // Ready after the first successful list of devices.
        if (!m_ready) {
            m_ready = true;
            emit readyChanged();
        }
        emit devicesChanged();
        emit activeInfoChanged();
        refreshBitrate();
    });
    connect(m_client, &NMClient::networksChanged, this, [this] {
        emit accessPointsChanged();
        emit activeInfoChanged();
        refreshBitrate();
    });
    connect(m_client, &NMClient::wirelessEnabledChanged, this, &NetworkState::wirelessEnabledChanged);
    connect(m_client, &NMClient::scanningChanged, this, &NetworkState::scanningChanged);
    connect(m_client, &NMClient::actionFinished, this, [this](bool ok, const QString &message) {
        if (m_busy) {
            m_busy = false;
            emit busyChanged();
        }
        if (m_lastMessage != message) {
            m_lastMessage = message;
            emit lastMessageChanged();
        }
        emit actionFinished(ok, message);
    });
}

bool NetworkState::active() const
{
    return m_client->active();
}

void NetworkState::setActive(bool active)
{
    if (m_client->active() == active)
        return;
    m_client->setActive(active);
    emit activeChanged();
    if (active)
        refreshBitrate();
}

QVariantList NetworkState::devices() const
{
    QVariantList out;
    const QList<NetDevice> list = m_client->devices();
    out.reserve(list.size());
    for (const NetDevice &device : list) {
        QVariantMap map;
        map.insert(QStringLiteral("path"), device.path);
        map.insert(QStringLiteral("iface"), device.iface);
        map.insert(QStringLiteral("type"), device.type);
        map.insert(QStringLiteral("state"), device.stateText);
        map.insert(QStringLiteral("connection"), device.connectionId);
        map.insert(QStringLiteral("ip4"), device.ip4Address);
        map.insert(QStringLiteral("gateway"), device.gateway);
        map.insert(QStringLiteral("dns"), device.dns.join(QStringLiteral(", ")));
        map.insert(QStringLiteral("mac"), device.mac);
        map.insert(QStringLiteral("active"), device.active);
        out.append(map);
    }
    return out;
}

QVariantList NetworkState::accessPoints() const
{
    QVariantList out;
    const QList<WifiNetwork> list = m_client->networks();
    out.reserve(list.size());
    for (const WifiNetwork &network : list) {
        QVariantMap map;
        map.insert(QStringLiteral("ssid"), network.ssid);
        map.insert(QStringLiteral("strength"), network.strength);
        map.insert(QStringLiteral("bars"), network.bars);
        map.insert(QStringLiteral("band"), network.band);
        map.insert(QStringLiteral("security"), network.security);
        map.insert(QStringLiteral("saved"), network.saved);
        map.insert(QStringLiteral("active"), network.active);
        map.insert(QStringLiteral("connecting"), network.connecting);
        out.append(map);
    }
    return out;
}

bool NetworkState::wirelessEnabled() const
{
    return m_client->wirelessEnabled();
}

QString NetworkState::wifiDevice() const
{
    const QList<NetDevice> devices = m_client->devices();
    const QString path = m_client->wifiDevicePath();
    if (!path.isEmpty()) {
        for (const NetDevice &device : devices) {
            if (device.path == path)
                return device.iface;
        }
    }
    for (const NetDevice &device : devices) {
        if (isWifiType(device.type))
            return device.iface;
    }
    return QString();
}

QVariantMap NetworkState::activeInfo() const
{
    QVariantMap map;

    QString ssid;
    QString connecting;
    int strength = -1;
    const QList<WifiNetwork> networks = m_client->networks();
    for (const WifiNetwork &network : networks) {
        if (network.connecting)
            connecting = network.ssid;
        if (network.active) {
            ssid = network.ssid;
            strength = network.strength;
            break;
        }
    }

    bool found = false;
    NetDevice device;
    const QList<NetDevice> devices = m_client->devices();
    const QString path = activeDevicePath();
    for (const NetDevice &entry : devices) {
        if (entry.path == path) {
            device = entry;
            found = true;
            break;
        }
    }

    map.insert(QStringLiteral("ssid"), ssid);
    map.insert(QStringLiteral("connecting"), connecting);
    map.insert(QStringLiteral("hotspot"), m_client->hotspot());
    map.insert(QStringLiteral("iface"), found ? device.iface : wifiDevice());
    map.insert(QStringLiteral("ip"), found ? device.ip4Address : QString());
    map.insert(QStringLiteral("gateway"), found ? device.gateway : QString());
    map.insert(QStringLiteral("dns"), found ? device.dns.join(QStringLiteral(", ")) : QString());
    map.insert(QStringLiteral("signal"),
               strength >= 0 ? QCoreApplication::translate("NetTools", "%%1").arg(strength) : QString());
    map.insert(QStringLiteral("speed"), formatSpeed(m_bitrate));
    map.insert(QStringLiteral("mac"), found ? device.mac : QString());
    return map;
}

bool NetworkState::scanning() const
{
    return m_client->scanning();
}

void NetworkState::requestScan()
{
    m_client->requestScan();
}

void NetworkState::connectTo(const QString &ssid, const QString &password, bool autoConnect)
{
    if (ssid.isEmpty())
        return;
    if (!m_busy) {
        m_busy = true;
        emit busyChanged();
    }
    m_client->connectTo(ssid, password, autoConnect);
}

void NetworkState::forget(const QString &ssid)
{
    if (ssid.isEmpty())
        return;
    if (!m_busy) {
        m_busy = true;
        emit busyChanged();
    }
    m_client->forget(ssid);
}

void NetworkState::setWirelessEnabled(bool enabled)
{
    m_client->setWirelessEnabled(enabled);
}

QString NetworkState::activeDevicePath() const
{
    const QList<NetDevice> devices = m_client->devices();
    const QString wifi = m_client->wifiDevicePath();
    for (const NetDevice &device : devices) {
        if (device.active && !wifi.isEmpty() && device.path == wifi)
            return device.path;
    }
    for (const NetDevice &device : devices) {
        if (device.active)
            return device.path;
    }
    return QString();
}

QVariantList NetworkState::addresses() const
{
    QVariantList out;
    const QString devicePath = activeDevicePath();
    if (devicePath.isEmpty())
        return out;

    const struct {
        const char *property;
        const char *family;
        const char *interface;
    } families[] = {
        { "Ip4Config", "IPv4", "org.freedesktop.NetworkManager.IP4Config" },
        { "Ip6Config", "IPv6", "org.freedesktop.NetworkManager.IP6Config" }
    };

    for (const auto &family : families) {
        const QVariant value = managerProperty(devicePath,
                                               QStringLiteral("org.freedesktop.NetworkManager.Device"),
                                               QString::fromLatin1(family.property));
        const QString configPath = value.value<QDBusObjectPath>().path();
        if (configPath.isEmpty() || configPath == QStringLiteral("/"))
            continue;
        const QList<QVariantMap> entries = addressEntries(
            managerProperty(configPath, QString::fromLatin1(family.interface),
                            QStringLiteral("AddressData")));
        for (const QVariantMap &entry : entries) {
            const QString address = entry.value(QStringLiteral("address")).toString();
            if (address.isEmpty())
                continue;
            const uint prefix = entry.value(QStringLiteral("prefix")).toUInt();
            QVariantMap row;
            row.insert(QStringLiteral("family"), QString::fromLatin1(family.family));
            row.insert(QStringLiteral("address"), QStringLiteral("%1/%2").arg(address).arg(prefix));
            out.append(row);
        }
    }
    return out;
}

void NetworkState::refreshBitrate()
{
    if (m_bitratePending)
        return;
    const QString path = m_client->wifiDevicePath();
    if (path.isEmpty()) {
        if (m_bitrate != 0.0) {
            m_bitrate = 0.0;
            emit activeInfoChanged();
        }
        return;
    }

    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.NetworkManager"), path,
        QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    message << QStringLiteral("org.freedesktop.NetworkManager.Device.Wireless")
            << QStringLiteral("Bitrate");

    m_bitratePending = true;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        m_bitratePending = false;
        const QDBusMessage reply = call->reply();
        call->deleteLater();
        double bits = 0.0;
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty())
            bits = unwrap(reply.arguments().first()).toDouble() * 1000.0;
        if (!qFuzzyCompare(bits + 1.0, m_bitrate + 1.0)) {
            m_bitrate = bits;
            emit activeInfoChanged();
        }
    });
}

PingToolItem::PingToolItem(QObject *parent)
    : PingTool(parent)
{
    connect(this, &PingTool::finished, this, [this] {
        emit runningChanged();
        emit statsChanged();
    });
}

QVariantList PingToolItem::samples() const
{
    QVariantList out;
    const QList<double> values = PingTool::samples();
    out.reserve(values.size());
    for (double value : values)
        out.append(value);
    return out;
}

void PingToolItem::start(const QString &host)
{
    PingTool::start(host);
    emit hostChanged();
    emit runningChanged();
    emit statsChanged();
}

void PingToolItem::stop()
{
    PingTool::stop();
    emit runningChanged();
}

QString PingToolItem::commandLine() const
{
    return PingTool::commandLine();
}

DnsToolItem::DnsToolItem(QObject *parent)
    : DnsTool(parent)
{
    connect(this, &DnsTool::lineReceived, this, [this](const QString &) {
        emit resultsChanged();
    });
    connect(this, &DnsTool::finished, this, [this] {
        if (m_running) {
            m_running = false;
            emit runningChanged();
        }
        emit resultsChanged();
    });
}

void DnsToolItem::start(const QString &host)
{
    if (!m_running) {
        m_running = true;
        emit runningChanged();
    }
    emit hostChanged();
    DnsTool::start(host);
    emit resultsChanged();
}

void DnsToolItem::stop()
{
    DnsTool::stop();
    if (m_running) {
        m_running = false;
        emit runningChanged();
    }
    emit resultsChanged();
}

QString DnsToolItem::commandLine() const
{
    return DnsTool::commandLine();
}

TraceToolItem::TraceToolItem(QObject *parent)
    : TraceTool(parent)
{
    connect(this, &TraceTool::lineReceived, this, [this](const QString &) {
        emit linesChanged();
    });
    connect(this, &TraceTool::unavailable, this, [this](const QString &) {
        emit availableChanged();
        emit runningChanged();
    });
    connect(this, &TraceTool::finished, this, [this] {
        emit runningChanged();
    });
}

void TraceToolItem::start(const QString &host)
{
    TraceTool::start(host);
    emit hostChanged();
    emit runningChanged();
    emit linesChanged();
}

void TraceToolItem::stop()
{
    TraceTool::stop();
    emit runningChanged();
}

QString TraceToolItem::commandLine() const
{
    return TraceTool::commandLine();
}

SpeedToolItem::SpeedToolItem(QObject *parent)
    : SpeedTool(parent)
{
    connect(this, &SpeedTool::unavailable, this, [this](const QString &) {
        emit availableChanged();
        emit runningChanged();
    });
    connect(this, &SpeedTool::finished, this, [this](bool, const QString &) {
        emit runningChanged();
        emit resultChanged();
    });
}

void SpeedToolItem::start(const QString &server)
{
    SpeedTool::start(server);
    emit runningChanged();
    emit resultChanged();
}

void SpeedToolItem::stop()
{
    SpeedTool::stop();
    emit runningChanged();
}

QString SpeedToolItem::commandLine() const
{
    return SpeedTool::commandLine();
}

PortsToolItem::PortsToolItem(QObject *parent)
    : PortsTool(parent)
{
    connect(this, &PortsTool::finished, this, [this](bool, const QString &) {
        emit runningChanged();
        emit availableChanged();
    });
}

QVariantList PortsToolItem::rowsList() const
{
    QVariantList out;
    const QList<PortRow> list = PortsTool::rows();
    out.reserve(list.size());
    for (const PortRow &row : list) {
        QVariantMap map;
        map.insert(QStringLiteral("proto"), row.proto);
        map.insert(QStringLiteral("local"), row.local);
        map.insert(QStringLiteral("process"), row.process);
        out.append(map);
    }
    return out;
}

void PortsToolItem::start()
{
    PortsTool::start();
    emit runningChanged();
}

void PortsToolItem::stop()
{
    PortsTool::stop();
    emit runningChanged();
}

QString PortsToolItem::commandLine() const
{
    return PortsTool::commandLine();
}

TailscaleStatusItem::TailscaleStatusItem(QObject *parent)
    : TailscaleStatus(parent)
{
    connect(this, &TailscaleStatus::unavailable, this, [this](const QString &) {
        emit availableChanged();
        emit runningChanged();
    });
    connect(this, &TailscaleStatus::changed, this, [this] {
        emit runningChanged();
    });
}

void TailscaleStatusItem::refresh()
{
    TailscaleStatus::refresh();
    emit runningChanged();
}

void TailscaleStatusItem::stop()
{
    TailscaleStatus::stop();
    emit runningChanged();
}

QString TailscaleStatusItem::commandLine() const
{
    return TailscaleStatus::commandLine();
}

BluetoothState::BluetoothState(QObject *parent)
    : QObject(parent)
    , m_client(new BluetoothClient(this))
{
    connect(m_client, &BluetoothClient::changed, this, &BluetoothState::changed);
    connect(m_client, &BluetoothClient::devicesChanged, this, &BluetoothState::devicesChanged);
    connect(m_client, &BluetoothClient::busyChanged, this, &BluetoothState::busyChanged);
    connect(m_client, &BluetoothClient::lastMessageChanged, this, &BluetoothState::lastMessageChanged);
    connect(m_client, &BluetoothClient::requestChanged, this, &BluetoothState::requestChanged);
    connect(m_client, &BluetoothClient::activeChanged, this, &BluetoothState::activeChanged);
    connect(m_client, &BluetoothClient::message, this, &BluetoothState::message);
    connect(m_client, &BluetoothClient::pairingChanged, this, &BluetoothState::pairingChanged);
    connect(m_client, &BluetoothClient::connectionLost, this, &BluetoothState::connectionLost);
}

bool BluetoothState::active() const
{
    return m_client->active();
}

void BluetoothState::setActive(bool active)
{
    m_client->setActive(active);
}

bool BluetoothState::available() const
{
    return m_client->available();
}

bool BluetoothState::powered() const
{
    return m_client->powered();
}

bool BluetoothState::discovering() const
{
    return m_client->discovering();
}

QString BluetoothState::adapterName() const
{
    return m_client->adapterName();
}

QString BluetoothState::adapterAlias() const
{
    return m_client->adapterAlias();
}

bool BluetoothState::discoverable() const
{
    return m_client->discoverable();
}

QString BluetoothState::problem() const
{
    return m_client->problem();
}

QString BluetoothState::pairingStep() const
{
    return m_client->pairingStep();
}

QString BluetoothState::pairingPath() const
{
    return m_client->pairingPath();
}

QVariantList BluetoothState::devices() const
{
    return m_client->devices();
}

QString BluetoothState::busyPath() const
{
    return m_client->busyPath();
}

QString BluetoothState::lastMessage() const
{
    return m_client->lastMessage();
}

QVariantMap BluetoothState::request() const
{
    return m_client->request();
}

void BluetoothState::refresh()
{
    m_client->refresh();
}

void BluetoothState::setPowered(bool powered)
{
    m_client->setPowered(powered);
}

void BluetoothState::startDiscovery()
{
    m_client->startDiscovery();
}

void BluetoothState::stopDiscovery()
{
    m_client->stopDiscovery();
}

void BluetoothState::pair(const QString &path)
{
    m_client->pair(path);
}

void BluetoothState::connectDevice(const QString &path, bool quiet)
{
    m_client->connectDevice(path, quiet);
}

void BluetoothState::disconnectDevice(const QString &path)
{
    m_client->disconnectDevice(path);
}

void BluetoothState::forget(const QString &path)
{
    m_client->forget(path);
}

void BluetoothState::cancelPairing(const QString &path)
{
    m_client->cancelPairing(path);
}

void BluetoothState::setDiscoverable(bool discoverable)
{
    m_client->setDiscoverable(discoverable);
}

void BluetoothState::unblock()
{
    m_client->unblock();
}

void BluetoothState::startService()
{
    m_client->startService();
}

void BluetoothState::answer(bool accepted, const QString &text)
{
    m_client->answer(accepted, text);
}

} // namespace konsolosnet::qml
