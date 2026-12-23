#include "bluetooth.h"

#include <QtDBus>

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QMetaType>
#include <QTimer>

#include <algorithm>
#include <cstdint>

#include <fcntl.h>
#include <unistd.h>

namespace konsolosnet {

namespace {

const QString kBluezService = QStringLiteral("org.bluez");
const QString kBluezRoot = QStringLiteral("/org/bluez");
const QString kObjectMgrPath = QStringLiteral("/");
const QString kPropsIface = QStringLiteral("org.freedesktop.DBus.Properties");
const QString kObjectMgrIface = QStringLiteral("org.freedesktop.DBus.ObjectManager");
const QString kAdapterIface = QStringLiteral("org.bluez.Adapter1");
const QString kDeviceIface = QStringLiteral("org.bluez.Device1");
const QString kAgentMgrIface = QStringLiteral("org.bluez.AgentManager1");
const QString kBatteryIface = QStringLiteral("org.bluez.Battery1");
const QString kAgentPath = QStringLiteral("/org/konsolos/btagent");

constexpr int kDiscoveryTimeoutMs = 30000;
constexpr int kRefreshThrottleMs = 400;
constexpr int kPairTimeoutMs = 60000;
constexpr int kConnectTimeoutMs = 30000;
constexpr uint kDiscoverableSeconds = 120;
constexpr qint64 kExpectedMs = 15000;

// Devices that someone in this program disconnected, with the time. Shared by all clients:
// the shell watches for lost headsets while the network app disconnects them.
QHash<QString, qint64> &expectedDisconnects()
{
    static QHash<QString, qint64> map;
    return map;
}

bool disconnectExpected(const QString &path)
{
    const qint64 at = expectedDisconnects().value(path, 0);
    return at > 0 && QDateTime::currentMSecsSinceEpoch() - at < kExpectedMs;
}

QString rfkillDir()
{
    return qEnvironmentVariable("KONSOLOS_RFKILL_DIR", QStringLiteral("/sys/class/rfkill"));
}

// Same as `rfkill unblock bluetooth`; the seat user may write to the device.
bool rfkillUnblock()
{
    struct Event {
        uint32_t index;
        uint8_t type, op, soft, hard;
    };
    const Event event{0, 2 /* bluetooth */, 3 /* change all */, 0, 0};
    static_assert(sizeof(Event) == 8);
    const int fd = ::open("/dev/rfkill", O_WRONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    const bool ok = ::write(fd, &event, sizeof event) == ssize_t(sizeof event);
    ::close(fd);
    return ok;
}

using InterfaceMap = QMap<QString, QVariantMap>;
using ObjectMap = QMap<QDBusObjectPath, InterfaceMap>;

QDBusMessage methodCall(const QString &path, const QString &iface, const QString &method)
{
    return QDBusMessage::createMethodCall(kBluezService, path, iface, method);
}

ObjectMap decodeManagedObjects(QDBusArgument arg)
{
    ObjectMap map;
    arg >> map;
    return map;
}

} // namespace

QString btErrorText(const QString &name, const QString &message)
{
    if (name == QLatin1String("org.bluez.Error.AuthenticationFailed"))
        return QCoreApplication::translate("BluetoothClient", "Kimlik doğrulama başarısız");
    if (name == QLatin1String("org.bluez.Error.AuthenticationCanceled"))
        return QCoreApplication::translate("BluetoothClient", "Eşleştirme iptal edildi");
    if (name == QLatin1String("org.bluez.Error.AuthenticationRejected"))
        return QCoreApplication::translate("BluetoothClient", "Eşleştirme reddedildi");
    if (name == QLatin1String("org.bluez.Error.AuthenticationTimeout"))
        return QCoreApplication::translate("BluetoothClient", "Eşleştirme zaman aşımına uğradı");
    if (name == QLatin1String("org.bluez.Error.ConnectionAttemptFailed"))
        return QCoreApplication::translate("BluetoothClient", "Bağlantı kurulamadı");
    if (name == QLatin1String("org.bluez.Error.AlreadyExists"))
        return QCoreApplication::translate("BluetoothClient", "Cihaz zaten kayıtlı");
    if (name == QLatin1String("org.bluez.Error.NotReady"))
        return QCoreApplication::translate("BluetoothClient", "Adaptör hazır değil");
    if (name == QLatin1String("org.bluez.Error.InProgress"))
        return QCoreApplication::translate("BluetoothClient", "İşlem sürüyor");
    // BlueZ reports a failed connection as Error.Failed with one of these as the text.
    if (message.contains(QLatin1String("page-timeout")) || message.contains(QLatin1String("connection-timeout")))
        return QCoreApplication::translate("BluetoothClient", "Cihaz yanıt vermiyor. Açık ve yakında mı?");
    if (message.contains(QLatin1String("key-missing")))
        return QCoreApplication::translate("BluetoothClient", "Cihaz bu eşleşmeyi unutmuş. Unutup yeniden eşleyin.");
    if (message.contains(QLatin1String("profile-unavailable")))
        return QCoreApplication::translate("BluetoothClient", "Cihazın ses hizmeti hazır değil. Kapatıp açın.");
    if (message.contains(QLatin1String("connection-refused")) || message.contains(QLatin1String("aborted-by-remote")))
        return QCoreApplication::translate("BluetoothClient", "Cihaz bağlantıyı reddetti. Başka bir yere bağlı olabilir.");
    if (message.contains(QLatin1String("connection-busy")))
        return QCoreApplication::translate("BluetoothClient", "Cihaz meşgul");
    if (message.startsWith(QLatin1String("br-connection-")) || message.startsWith(QLatin1String("le-connection-")))
        return QCoreApplication::translate("BluetoothClient", "Bağlantı kurulamadı");
    if (name == QLatin1String("org.bluez.Error.Blocked"))
        return QCoreApplication::translate("BluetoothClient", "Bluetooth telsizi engelli");
    if (!message.isEmpty())
        return message;
    return QCoreApplication::translate("BluetoothClient", "İşlem başarısız");
}

QString btIconName(const QString &icon)
{
    const QString lower = icon.toLower();
    if (lower == QLatin1String("audio-card") || lower == QLatin1String("audio-speakers"))
        return QStringLiteral("speaker");
    if (lower.contains(QLatin1String("audio")))
        return QStringLiteral("audio");
    if (lower.contains(QLatin1String("keyboard")))
        return QStringLiteral("keyboard");
    if (lower.contains(QLatin1String("mouse")) || lower.contains(QLatin1String("tablet")))
        return QStringLiteral("mouse");
    if (lower.contains(QLatin1String("phone")) || lower.contains(QLatin1String("modem")))
        return QStringLiteral("phone");
    if (lower.contains(QLatin1String("computer")))
        return QStringLiteral("computer");
    if (lower.contains(QLatin1String("gaming")) || lower.contains(QLatin1String("gamepad")))
        return QStringLiteral("gamepad");
    return QStringLiteral("other");
}

QString btFormatPasskey(uint passkey)
{
    const uint v = passkey > 999999u ? 0u : passkey;
    return QString::number(v).rightJustified(6, QLatin1Char('0'));
}

bool btValidPasskey(const QString &text)
{
    if (text.isEmpty() || text.size() > 6)
        return false;
    for (const QChar c : text) {
        if (!c.isDigit())
            return false;
    }
    bool ok = false;
    const uint value = text.toUInt(&ok);
    return ok && value <= 999999u;
}

bool btValidPin(const QString &text)
{
    return text.size() >= 1 && text.size() <= 16;
}

bool btHasRealName(const QString &alias, const QString &address)
{
    if (alias.isEmpty())
        return false;
    if (address.isEmpty())
        return true;
    if (alias.compare(address, Qt::CaseInsensitive) == 0)
        return false;
    QString dashed = address;
    dashed.replace(QLatin1Char(':'), QLatin1Char('-'));
    if (alias.compare(dashed, Qt::CaseInsensitive) == 0)
        return false;
    return true;
}

bool btSortLess(const QVariantMap &a, const QVariantMap &b)
{
    const bool ac = a.value(QStringLiteral("connected")).toBool();
    const bool bc = b.value(QStringLiteral("connected")).toBool();
    if (ac != bc)
        return ac;

    const bool ap = a.value(QStringLiteral("paired")).toBool();
    const bool bp = b.value(QStringLiteral("paired")).toBool();
    if (ap != bp)
        return ap;

    const bool an = btHasRealName(a.value(QStringLiteral("name")).toString(),
                                  a.value(QStringLiteral("address")).toString());
    const bool bn = btHasRealName(b.value(QStringLiteral("name")).toString(),
                                  b.value(QStringLiteral("address")).toString());
    if (an != bn)
        return an;

    const int ar = a.value(QStringLiteral("rssi")).toInt();
    const int br = b.value(QStringLiteral("rssi")).toInt();
    if (ar != br)
        return ar > br;

    return QString::compare(a.value(QStringLiteral("name")).toString(),
                            b.value(QStringLiteral("name")).toString(),
                            Qt::CaseInsensitive) < 0;
}

bool btIsAudioService(const QString &uuid)
{
    static const QStringList services{
        QStringLiteral("00001108"), QStringLiteral("0000110a"), QStringLiteral("0000110b"),
        QStringLiteral("0000110c"), QStringLiteral("0000110d"), QStringLiteral("0000110e"),
        QStringLiteral("0000110f"), QStringLiteral("00001112"), QStringLiteral("0000111e"),
        QStringLiteral("0000111f"),
    };
    return uuid.endsWith(QLatin1String("-0000-1000-8000-00805f9b34fb"), Qt::CaseInsensitive)
        && services.contains(uuid.left(8).toLower());
}

int btRfkillState(const QString &dir)
{
    const auto read = [](const QString &path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed() : QByteArray();
    };
    int state = 0;
    const QStringList entries = QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        const QString base = dir + QLatin1Char('/') + entry;
        if (read(base + QStringLiteral("/type")) != "bluetooth")
            continue;
        if (read(base + QStringLiteral("/hard")) == "1")
            return 2;
        if (read(base + QStringLiteral("/soft")) == "1")
            state = 1;
    }
    return state;
}

BluetoothClient::BluetoothClient(QObject *parent)
    : QObject(parent)
{
    m_discoveryTimer = new QTimer(this);
    m_discoveryTimer->setSingleShot(true);
    connect(m_discoveryTimer, &QTimer::timeout, this, &BluetoothClient::onDiscoveryTimeout);

    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(kRefreshThrottleMs);
    connect(m_refreshTimer, &QTimer::timeout, this, &BluetoothClient::runDelayedRefresh);

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        qWarning("konsolosnet: no system bus, cannot read Bluetooth");
        return;
    }

    (void)bus.connect(kBluezService, kObjectMgrPath, kObjectMgrIface,
                      QStringLiteral("InterfacesAdded"), this,
                      SLOT(onInterfacesAdded(QDBusMessage)));
    (void)bus.connect(kBluezService, kObjectMgrPath, kObjectMgrIface,
                      QStringLiteral("InterfacesRemoved"), QStringLiteral("oas"), this,
                      SLOT(onInterfacesRemoved(QDBusObjectPath,QStringList)));
    (void)bus.connect(kBluezService, QString(), kPropsIface, QStringLiteral("PropertiesChanged"),
                      QStringLiteral("sa{sv}as"), this,
                      SLOT(onPropertiesChanged(QString,QVariantMap,QStringList,QDBusMessage)));
    (void)bus.connect(QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
                      QStringLiteral("org.freedesktop.DBus"), QStringLiteral("NameOwnerChanged"),
                      QStringLiteral("sss"), this,
                      SLOT(onNameOwnerChanged(QString,QString,QString)));

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
        QStringLiteral("org.freedesktop.DBus"), QStringLiteral("GetNameOwner"));
    msg << kBluezService;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QDBusMessage reply = inner->reply();
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty())
            m_bluezOwner = reply.arguments().first().toString();
        m_ownerKnown = true;
        updateProblem();
        if (m_active && !m_bluezOwner.isEmpty())
            refresh();
    });
}

BluetoothClient::~BluetoothClient()
{
    if (hasPendingReply())
        replyAgentError(QStringLiteral("org.bluez.Error.Canceled"));
    stopDiscovery();
    unregisterAgent();
}

void BluetoothClient::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    emit activeChanged();
    if (m_active) {
        refresh();
    } else {
        stopDiscovery();
        if (m_refreshTimer)
            m_refreshTimer->stop();
    }
}

void BluetoothClient::refresh()
{
    updateProblem();
    requestManagedObjects();
}

void BluetoothClient::setPowered(bool powered)
{
    if (m_adapterPath.isEmpty()) {
        setMessage(QCoreApplication::translate("BluetoothClient", "Adaptör bulunamadı"), true);
        return;
    }
    if (m_powered == powered)
        return;
    if (!powered) {
        for (const QVariant &device : std::as_const(m_devices))
            expectedDisconnects().insert(device.toMap().value(QStringLiteral("path")).toString(),
                                         QDateTime::currentMSecsSinceEpoch());
    }

    QDBusMessage msg = methodCall(m_adapterPath, kPropsIface, QStringLiteral("Set"));
    msg << kAdapterIface << QStringLiteral("Powered") << QVariant::fromValue(QDBusVariant(powered));
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, powered](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError()) {
            setMessage(btErrorText(reply.error().name(), reply.error().message()), true);
            return;
        }
        setMessage(powered ? QCoreApplication::translate("BluetoothClient", "Bluetooth açıldı") : QCoreApplication::translate("BluetoothClient", "Bluetooth kapatıldı"), false);
        scheduleRefresh();
    });
}

void BluetoothClient::setDiscoverable(bool discoverable)
{
    if (m_adapterPath.isEmpty() || m_discoverable == discoverable)
        return;
    const auto set = [this](const QString &name, const QVariant &value) {
        QDBusMessage msg = methodCall(m_adapterPath, kPropsIface, QStringLiteral("Set"));
        msg << kAdapterIface << name << QVariant::fromValue(QDBusVariant(value));
        return QDBusConnection::systemBus().asyncCall(msg);
    };
    if (discoverable) {
        set(QStringLiteral("DiscoverableTimeout"), QVariant::fromValue(kDiscoverableSeconds));
        // A device that starts the pairing itself needs the agent.
        set(QStringLiteral("Pairable"), true);
        registerAgent();
    }
    auto *watcher = new QDBusPendingCallWatcher(set(QStringLiteral("Discoverable"), discoverable), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError())
            setMessage(btErrorText(reply.error().name(), reply.error().message()), true);
        scheduleRefresh();
    });
}

void BluetoothClient::unblock()
{
    if (!rfkillUnblock()) {
        setMessage(QCoreApplication::translate("BluetoothClient", "Engel kaldırılamadı"), true);
        return;
    }
    // BlueZ needs a moment to see the change.
    QTimer::singleShot(600, this, [this] {
        updateProblem();
        setPowered(true);
    });
}

void BluetoothClient::startService()
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
        QStringLiteral("org.freedesktop.DBus"), QStringLiteral("StartServiceByName"));
    msg << kBluezService << uint(0);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        if (inner->isError())
            setMessage(QCoreApplication::translate("BluetoothClient", "Bluetooth hizmeti başlatılamadı"), true);
        else
            refresh();
    });
}

void BluetoothClient::startDiscovery()
{
    if (m_adapterPath.isEmpty()) {
        setMessage(QCoreApplication::translate("BluetoothClient", "Adaptör bulunamadı"), true);
        return;
    }
    if (!m_powered) {
        setMessage(QCoreApplication::translate("BluetoothClient", "Önce Bluetooth'u aç"), true);
        return;
    }
    if (m_discovering)
        return;

    QDBusMessage filterMsg = methodCall(m_adapterPath, kAdapterIface,
                                        QStringLiteral("SetDiscoveryFilter"));
    QVariantMap filter;
    filter.insert(QStringLiteral("Transport"), QStringLiteral("auto"));
    filterMsg << QVariant::fromValue(filter);

    auto *first = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(filterMsg), this);
    connect(first, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();

        QDBusMessage startMsg = methodCall(m_adapterPath, kAdapterIface,
                                           QStringLiteral("StartDiscovery"));
        auto *second = new QDBusPendingCallWatcher(
            QDBusConnection::systemBus().asyncCall(startMsg), this);
        connect(second, &QDBusPendingCallWatcher::finished, this,
                [this](QDBusPendingCallWatcher *inner2) {
            inner2->deleteLater();
            QDBusPendingReply<> reply = *inner2;
            if (reply.isError()) {
                if (reply.error().name() != QLatin1String("org.bluez.Error.InProgress"))
                    setMessage(btErrorText(reply.error().name(), reply.error().message()), true);
                return;
            }
            if (m_discoveryTimer)
                m_discoveryTimer->start(kDiscoveryTimeoutMs);
            scheduleRefresh();
        });
    });
}

void BluetoothClient::stopDiscovery()
{
    if (m_discoveryTimer)
        m_discoveryTimer->stop();
    if (m_adapterPath.isEmpty() || !m_discovering)
        return;
    QDBusMessage msg = methodCall(m_adapterPath, kAdapterIface, QStringLiteral("StopDiscovery"));
    QDBusConnection::systemBus().asyncCall(msg);
    scheduleRefresh();
}

void BluetoothClient::pair(const QString &path)
{
    if (path.isEmpty())
        return;
    if (!m_pairingPath.isEmpty() && m_pairingPath != path) {
        setMessage(QCoreApplication::translate("BluetoothClient", "Başka bir eşleştirme sürüyor"), true);
        return;
    }
    if (m_adapterPath.isEmpty() || !m_powered) {
        setMessage(QCoreApplication::translate("BluetoothClient", "Bluetooth kapalı"), true);
        return;
    }

    setPairing(path, QStringLiteral("pairing"));
    setBusy(path);

    registerAgent([this, path](bool ok) {
        if (!ok) {
            setMessage(QCoreApplication::translate("BluetoothClient", "Eşleştirme hizmeti başlatılamadı"), true);
            clearRequest();
            clearPairing();
            scheduleRefresh();
            return;
        }
        if (m_pairingPath != path)
            return;

        QDBusMessage stopMsg = methodCall(m_adapterPath, kAdapterIface,
                                          QStringLiteral("StopDiscovery"));
        auto *watcher = new QDBusPendingCallWatcher(
            QDBusConnection::systemBus().asyncCall(stopMsg), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this,
                [this, path](QDBusPendingCallWatcher *inner) {
            inner->deleteLater();
            if (m_pairingPath != path)
                return;
            doPair(path);
        });
    });
}

void BluetoothClient::doPair(const QString &path)
{
    QDBusMessage msg = methodCall(path, kDeviceIface, QStringLiteral("Pair"));
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(msg, kPairTimeoutMs), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, path](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;

        // A late error from our own cancel must not disturb a new pairing.
        if (m_pairingPath != path) {
            clearRequest();
            if (m_pairingPath.isEmpty())
                setMessage(QCoreApplication::translate("BluetoothClient", "Eşleştirme iptal edildi"), false);
            scheduleRefresh();
            return;
        }

        if (reply.isError()) {
            const QString text = btErrorText(reply.error().name(), reply.error().message());
            replyAgentError(QStringLiteral("org.bluez.Error.Rejected"));
            clearRequest();
            clearPairing();
            setMessage(text, true);
            scheduleRefresh();
            return;
        }

        QDBusMessage trust = methodCall(path, kPropsIface, QStringLiteral("Set"));
        trust << kDeviceIface << QStringLiteral("Trusted") << QVariant::fromValue(QDBusVariant(true));
        QDBusConnection::systemBus().asyncCall(trust);
        setPairing(path, QStringLiteral("connecting"));

        QDBusMessage connectMsg = methodCall(path, kDeviceIface, QStringLiteral("Connect"));
        auto *next = new QDBusPendingCallWatcher(
            QDBusConnection::systemBus().asyncCall(connectMsg, kConnectTimeoutMs), this);
        connect(next, &QDBusPendingCallWatcher::finished, this,
                [this, path](QDBusPendingCallWatcher *inner2) {
            inner2->deleteLater();
            QDBusPendingReply<> creply = *inner2;
            if (m_pairingPath != path) {
                clearRequest();
                scheduleRefresh();
                return;
            }
            clearRequest();
            clearPairing();
            if (creply.isError())
                setMessage(btErrorText(creply.error().name(), creply.error().message()), true);
            else
                setMessage(QCoreApplication::translate("BluetoothClient", "Eşleştirildi"), false);
            scheduleRefresh();
        });
    });
}

void BluetoothClient::connectDevice(const QString &path, bool quiet)
{
    if (path.isEmpty())
        return;
    setBusy(path);
    QDBusMessage msg = methodCall(path, kDeviceIface, QStringLiteral("Connect"));
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(msg, kConnectTimeoutMs), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, quiet](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        setBusy(QString());
        QDBusPendingReply<> reply = *inner;
        if (quiet) {
            scheduleRefresh();
            return;
        }
        if (reply.isError())
            setMessage(btErrorText(reply.error().name(), reply.error().message()), true);
        else
            setMessage(QCoreApplication::translate("BluetoothClient", "Bağlanıldı"), false);
        scheduleRefresh();
    });
}

void BluetoothClient::disconnectDevice(const QString &path)
{
    if (path.isEmpty())
        return;
    setBusy(path);
    expectedDisconnects().insert(path, QDateTime::currentMSecsSinceEpoch());
    QDBusMessage msg = methodCall(path, kDeviceIface, QStringLiteral("Disconnect"));
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        setBusy(QString());
        QDBusPendingReply<> reply = *inner;
        if (reply.isError())
            setMessage(btErrorText(reply.error().name(), reply.error().message()), true);
        else
            setMessage(QCoreApplication::translate("BluetoothClient", "Bağlantı kesildi"), false);
        scheduleRefresh();
    });
}

void BluetoothClient::forget(const QString &path)
{
    if (path.isEmpty() || m_adapterPath.isEmpty())
        return;

    QDBusMessage msg = methodCall(m_adapterPath, kAdapterIface, QStringLiteral("RemoveDevice"));
    msg << QDBusObjectPath(path);
    expectedDisconnects().insert(path, QDateTime::currentMSecsSinceEpoch());
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError())
            setMessage(btErrorText(reply.error().name(), reply.error().message()), true);
        else
            setMessage(QCoreApplication::translate("BluetoothClient", "Cihaz unutuldu"), false);
        scheduleRefresh();
    });
}

void BluetoothClient::cancelPairing(const QString &path)
{
    if (m_pairingPath.isEmpty() && !hasPendingReply())
        return;
    if (!path.isEmpty() && !m_pairingPath.isEmpty() && m_pairingPath != path
        && !m_pendingDevice.isEmpty() && m_pendingDevice != path)
        return;

    QStringList targets;
    if (!m_pairingPath.isEmpty())
        targets.append(m_pairingPath);
    if (!m_pendingDevice.isEmpty() && !targets.contains(m_pendingDevice))
        targets.append(m_pendingDevice);

    replyAgentError(QStringLiteral("org.bluez.Error.Canceled"));
    clearRequest();

    for (const QString &target : targets) {
        QDBusConnection::systemBus().asyncCall(
            methodCall(target, kDeviceIface, QStringLiteral("CancelPairing")));
    }

    clearPairing();
    scheduleRefresh();
}

void BluetoothClient::answer(bool accepted, const QString &text)
{
    const QString kind = m_request.value(QStringLiteral("kind")).toString();

    if (!accepted) {
        const bool pairing = !m_pairingPath.isEmpty();
        const QString target = pairing ? m_pairingPath : m_pendingDevice;
        replyAgentError(QStringLiteral("org.bluez.Error.Rejected"));
        clearRequest();
        if (pairing) {
            if (!target.isEmpty()) {
                QDBusConnection::systemBus().asyncCall(
                    methodCall(target, kDeviceIface, QStringLiteral("CancelPairing")));
            }
            clearPairing();
            scheduleRefresh();
        }
        return;
    }

    if (!hasPendingReply()) {
        clearRequest();
        return;
    }

    if (kind == QLatin1String("confirm") || kind == QLatin1String("authorize")) {
        replyAgentValue();
        clearRequest();
        return;
    }
    if (kind == QLatin1String("pin")) {
        if (!btValidPin(text)) {
            setMessage(QCoreApplication::translate("BluetoothClient", "Kod 1-16 karakter olmalı"), true);
            return;
        }
        replyAgentValue(text);
        clearRequest();
        return;
    }
    if (kind == QLatin1String("passkey")) {
        if (!btValidPasskey(text)) {
            setMessage(QCoreApplication::translate("BluetoothClient", "Kod 0-999999 arası olmalı"), true);
            return;
        }
        replyAgentValue(uint(text.toUInt()));
        clearRequest();
        return;
    }
    replyAgentValue();
    clearRequest();
}

void BluetoothClient::scheduleRefresh()
{
    if (!m_refreshTimer)
        return;
    // Debouncing: signals that arrive before the time is up do not restart the timer.
    if (m_refreshTimer->isActive())
        return;
    m_refreshTimer->start(kRefreshThrottleMs);
}

void BluetoothClient::runDelayedRefresh()
{
    refresh();
}

void BluetoothClient::requestManagedObjects()
{
    if (m_objectsPending)
        return;
    if (m_bluezOwner.isEmpty())
        return;

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;

    m_objectsPending = true;
    QDBusMessage msg = methodCall(kObjectMgrPath, kObjectMgrIface,
                                  QStringLiteral("GetManagedObjects"));
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        m_objectsPending = false;
        m_objectsSeen = true;

        const QDBusMessage reply = inner->reply();
        if (reply.type() == QDBusMessage::ErrorMessage || reply.arguments().isEmpty())
            return;

        const ObjectMap objects =
            decodeManagedObjects(reply.arguments().first().value<QDBusArgument>());

        QString adapterPath;
        QVariantMap adapterProps;
        for (auto it = objects.constBegin(); it != objects.constEnd(); ++it) {
            const auto found = it->constFind(kAdapterIface);
            if (found == it->constEnd())
                continue;
            adapterPath = it.key().path();
            adapterProps = found.value();
            break;
        }

        QVariantList list;
        if (!adapterPath.isEmpty()) {
            const QString prefix = adapterPath + QLatin1Char('/');
            for (auto it = objects.constBegin(); it != objects.constEnd(); ++it) {
                const QString path = it.key().path();
                if (!path.startsWith(prefix))
                    continue;
                const auto devIt = it->constFind(kDeviceIface);
                if (devIt == it->constEnd())
                    continue;
                const QVariantMap props = devIt.value();

                QVariantMap row;
                row.insert(QStringLiteral("path"), path);
                const QString address = props.value(QStringLiteral("Address")).toString();
                QString alias = props.value(QStringLiteral("Alias")).toString();
                if (alias.isEmpty())
                    alias = address;
                row.insert(QStringLiteral("address"), address);
                row.insert(QStringLiteral("name"), alias);
                row.insert(QStringLiteral("icon"),
                           btIconName(props.value(QStringLiteral("Icon")).toString()));
                row.insert(QStringLiteral("paired"),
                           props.value(QStringLiteral("Paired")).toBool());
                const QStringList uuids = props.value(QStringLiteral("UUIDs")).toStringList();
                row.insert(QStringLiteral("audio"),
                           row.value(QStringLiteral("icon")).toString() == QLatin1String("audio")
                               || row.value(QStringLiteral("icon")).toString() == QLatin1String("speaker")
                               || uuids.contains(QStringLiteral("0000110b-0000-1000-8000-00805f9b34fb"),
                                                 Qt::CaseInsensitive));
                row.insert(QStringLiteral("trusted"),
                           props.value(QStringLiteral("Trusted")).toBool());
                row.insert(QStringLiteral("connected"),
                           props.value(QStringLiteral("Connected")).toBool());
                row.insert(QStringLiteral("rssi"),
                           props.value(QStringLiteral("RSSI")).toInt());

                int battery = -1;
                const auto batIt = it->constFind(kBatteryIface);
                if (batIt != it->constEnd())
                    battery = batIt.value().value(QStringLiteral("Percentage")).toInt();
                row.insert(QStringLiteral("battery"), battery);

                QString state;
                if (props.value(QStringLiteral("Connected")).toBool())
                    state = QCoreApplication::translate("BluetoothClient", "bağlı");
                else if (props.value(QStringLiteral("Paired")).toBool())
                    state = QCoreApplication::translate("BluetoothClient", "eşli");
                row.insert(QStringLiteral("state"), state);

                list.append(row);
            }

            std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
                return btSortLess(a.toMap(), b.toMap());
            });
        }

        const QString alias = adapterProps.value(QStringLiteral("Alias")).toString();
        const bool discoverable = adapterProps.value(QStringLiteral("Discoverable")).toBool();
        const bool touched = m_adapterAlias != alias || m_discoverable != discoverable;
        m_adapterAlias = alias;
        m_discoverable = discoverable;
        applyManagedObjects(adapterPath, list,
                            adapterProps.value(QStringLiteral("Powered")).toBool(),
                            adapterProps.value(QStringLiteral("Discovering")).toBool());
        updateProblem();
        if (touched)
            emit changed();
    });
}

void BluetoothClient::applyManagedObjects(const QString &adapterPath, const QVariantList &devices,
                                          bool powered, bool discovering)
{
    const QString name = adapterPath.section(QLatin1Char('/'), -1);
    setStatus(!adapterPath.isEmpty(), powered, discovering, name, adapterPath);

    if (m_devices != devices) {
        const QVariantList before = m_devices;
        m_devices = devices;
        emit devicesChanged();
        for (const QVariant &old : before) {
            const QVariantMap device = old.toMap();
            if (!device.value(QStringLiteral("connected")).toBool())
                continue;
            for (const QVariant &now : devices) {
                const QVariantMap row = now.toMap();
                if (row.value(QStringLiteral("path")) == device.value(QStringLiteral("path"))
                    && !row.value(QStringLiteral("connected")).toBool())
                    noteLost(device);
            }
        }
    }
}

void BluetoothClient::noteLost(const QVariantMap &device)
{
    const QString path = device.value(QStringLiteral("path")).toString();
    if (!device.value(QStringLiteral("paired")).toBool() || m_pairingPath == path || disconnectExpected(path))
        return;
    emit connectionLost(path, device.value(QStringLiteral("name")).toString(),
                        device.value(QStringLiteral("audio")).toBool());
}

void BluetoothClient::updateProblem()
{
    QString problem;
    const int rfkill = btRfkillState(rfkillDir());
    if (rfkill == 2)
        problem = QStringLiteral("blocked-hard");
    else if (rfkill == 1)
        problem = QStringLiteral("blocked");
    else if (m_ownerKnown && m_bluezOwner.isEmpty())
        problem = QStringLiteral("service");
    else if (m_ownerKnown && !m_objectsPending && m_objectsSeen && !m_available)
        problem = QStringLiteral("adapter");
    if (m_problem == problem)
        return;
    m_problem = problem;
    emit changed();
}

void BluetoothClient::setPairing(const QString &path, const QString &step)
{
    if (m_pairingPath == path && m_pairingStep == step)
        return;
    m_pairingPath = path;
    m_pairingStep = step;
    emit pairingChanged();
}

void BluetoothClient::setStatus(bool available, bool powered, bool discovering,
                                const QString &adapterName, const QString &adapterPath)
{
    bool touched = false;
    if (m_available != available) { m_available = available; touched = true; }
    if (m_powered != powered) { m_powered = powered; touched = true; }
    if (m_discovering != discovering) { m_discovering = discovering; touched = true; }
    if (m_adapterName != adapterName) { m_adapterName = adapterName; touched = true; }
    if (m_adapterPath != adapterPath) { m_adapterPath = adapterPath; touched = true; }
    if (touched)
        emit changed();
}

void BluetoothClient::setBusy(const QString &path)
{
    if (m_busyPath == path)
        return;
    m_busyPath = path;
    emit busyChanged();
}

void BluetoothClient::setMessage(const QString &text, bool error)
{
    m_lastMessage = text;
    emit lastMessageChanged();
    emit message(text, error);
}

void BluetoothClient::clearRequest()
{
    if (m_request.isEmpty())
        return;
    m_request.clear();
    emit requestChanged();
}

void BluetoothClient::clearPairing()
{
    setPairing(QString(), QString());
    setBusy(QString());
}

void BluetoothClient::onInterfacesAdded(const QDBusMessage &message)
{
    Q_UNUSED(message)
    scheduleRefresh();
}

void BluetoothClient::onInterfacesRemoved(const QDBusObjectPath &path, const QStringList &interfaces)
{
    Q_UNUSED(path)
    Q_UNUSED(interfaces)
    scheduleRefresh();
}

void BluetoothClient::onPropertiesChanged(const QString &interface, const QVariantMap &changed,
                                          const QStringList &invalidated, const QDBusMessage &message)
{
    Q_UNUSED(invalidated)
    // Told at once: whatever is playing has to stop before it moves to the speaker.
    if (interface == kDeviceIface && changed.contains(QStringLiteral("Connected"))
        && !changed.value(QStringLiteral("Connected")).toBool()) {
        for (qsizetype i = 0; i < m_devices.size(); ++i) {
            QVariantMap device = m_devices.at(i).toMap();
            if (device.value(QStringLiteral("path")).toString() != message.path()
                || !device.value(QStringLiteral("connected")).toBool())
                continue;
            const QVariantMap before = device;
            device.insert(QStringLiteral("connected"), false);
            m_devices[i] = device;
            emit devicesChanged();
            noteLost(before);
            break;
        }
    }
    if (interface == kAdapterIface || interface == kDeviceIface || interface == kBatteryIface)
        scheduleRefresh();
}

void BluetoothClient::onNameOwnerChanged(const QString &name, const QString &oldOwner,
                                         const QString &newOwner)
{
    Q_UNUSED(oldOwner)
    if (name != kBluezService)
        return;

    m_bluezOwner = newOwner;
    m_ownerKnown = true;
    if (newOwner.isEmpty()) {
        if (!m_devices.isEmpty()) {
            const QVariantList before = m_devices;
            m_devices.clear();
            emit devicesChanged();
            for (const QVariant &device : before) {
                if (device.toMap().value(QStringLiteral("connected")).toBool())
                    noteLost(device.toMap());
            }
        }
        setStatus(false, false, false, QString(), QString());
        replyAgentError(QStringLiteral("org.bluez.Error.Canceled"));
        clearRequest();
        clearPairing();
        m_agentRegistered = false;
        updateProblem();
        return;
    }
    refresh();
}

void BluetoothClient::onDiscoveryTimeout()
{
    stopDiscovery();
}

bool BluetoothClient::acceptAgentCall(const QDBusMessage &msg) const
{
    const QString sender = msg.service();
    if (sender.isEmpty() || m_bluezOwner.isEmpty())
        return false;
    return sender == m_bluezOwner;
}

bool BluetoothClient::hasPendingReply() const
{
    return m_pendingReply.type() == QDBusMessage::MethodCallMessage;
}

bool BluetoothClient::deviceIsPairedTrusted(const QString &path) const
{
    for (const QVariant &v : m_devices) {
        const QVariantMap dev = v.toMap();
        if (dev.value(QStringLiteral("path")).toString() != path)
            continue;
        return dev.value(QStringLiteral("paired")).toBool()
            && dev.value(QStringLiteral("trusted")).toBool();
    }
    return false;
}

QString BluetoothClient::deviceName(const QString &path) const
{
    for (const QVariant &v : m_devices) {
        const QVariantMap dev = v.toMap();
        if (dev.value(QStringLiteral("path")).toString() == path)
            return dev.value(QStringLiteral("name")).toString();
    }
    return QString();
}

void BluetoothClient::rejectAgent(const QDBusMessage &msg)
{
    QDBusConnection::systemBus().send(msg.createErrorReply(
        QStringLiteral("org.bluez.Error.Rejected"), QCoreApplication::translate("BluetoothClient", "Reddedildi")));
}

void BluetoothClient::holdAgent(const QDBusMessage &msg, const QString &kind,
                                const QString &devicePath, const QString &code, uint entered)
{
    m_pendingReply = msg;
    m_pendingDevice = devicePath;

    QVariantMap req;
    req.insert(QStringLiteral("kind"), kind);
    req.insert(QStringLiteral("deviceName"), deviceName(devicePath));
    req.insert(QStringLiteral("code"), code);
    req.insert(QStringLiteral("entered"), int(entered));
    m_request = req;
    emit requestChanged();
}

void BluetoothClient::replyAgentValue(const QVariant &value)
{
    if (!hasPendingReply())
        return;
    QDBusMessage reply = value.isValid() ? m_pendingReply.createReply(QVariantList{value})
                                         : m_pendingReply.createReply();
    QDBusConnection::systemBus().send(reply);
    m_pendingReply = QDBusMessage();
    m_pendingDevice.clear();
}

void BluetoothClient::replyAgentError(const QString &errName)
{
    if (!hasPendingReply())
        return;
    QDBusConnection::systemBus().send(
        m_pendingReply.createErrorReply(errName, QCoreApplication::translate("BluetoothClient", "Reddedildi")));
    m_pendingReply = QDBusMessage();
    m_pendingDevice.clear();
}

void BluetoothClient::handleAgentRelease(const QDBusMessage &msg)
{
    if (!acceptAgentCall(msg))
        return;
    m_agentRegistered = false;
}

void BluetoothClient::handleAgentPin(const QString &devicePath, const QDBusMessage &msg)
{
    if (!acceptAgentCall(msg) || devicePath != m_pairingPath || hasPendingReply()) {
        rejectAgent(msg);
        return;
    }
    holdAgent(msg, QStringLiteral("pin"), devicePath, QString(), 0);
}

void BluetoothClient::handleAgentDisplayPin(const QString &devicePath, const QString &pin,
                                            const QDBusMessage &msg)
{
    if (!acceptAgentCall(msg))
        return;
    if (m_pairingPath.isEmpty() || devicePath != m_pairingPath)
        return;
    if (hasPendingReply())
        return;

    QVariantMap req;
    req.insert(QStringLiteral("kind"), QStringLiteral("display"));
    req.insert(QStringLiteral("deviceName"), deviceName(devicePath));
    req.insert(QStringLiteral("code"), pin);
    req.insert(QStringLiteral("entered"), int(pin.size()));
    m_request = req;
    emit requestChanged();
}

void BluetoothClient::handleAgentPasskey(const QString &devicePath, const QDBusMessage &msg)
{
    if (!acceptAgentCall(msg) || devicePath != m_pairingPath || hasPendingReply()) {
        rejectAgent(msg);
        return;
    }
    holdAgent(msg, QStringLiteral("passkey"), devicePath, QString(), 0);
}

void BluetoothClient::handleAgentDisplayPasskey(const QString &devicePath, uint passkey,
                                                 uint entered, const QDBusMessage &msg)
{
    if (!acceptAgentCall(msg))
        return;
    if (m_pairingPath.isEmpty() || devicePath != m_pairingPath)
        return;
    if (hasPendingReply())
        return;

    QVariantMap req;
    req.insert(QStringLiteral("kind"), QStringLiteral("display"));
    req.insert(QStringLiteral("deviceName"), deviceName(devicePath));
    req.insert(QStringLiteral("code"), btFormatPasskey(passkey));
    req.insert(QStringLiteral("entered"), int(entered));
    m_request = req;
    emit requestChanged();
}

void BluetoothClient::handleAgentConfirm(const QString &devicePath, uint passkey,
                                         const QDBusMessage &msg)
{
    if (!acceptAgentCall(msg) || devicePath != m_pairingPath || hasPendingReply()) {
        rejectAgent(msg);
        return;
    }
    holdAgent(msg, QStringLiteral("confirm"), devicePath, btFormatPasskey(passkey), 0);
}

void BluetoothClient::handleAgentAuthorize(const QString &devicePath, const QDBusMessage &msg)
{
    if (!acceptAgentCall(msg) || devicePath != m_pairingPath || hasPendingReply()) {
        rejectAgent(msg);
        return;
    }
    holdAgent(msg, QStringLiteral("authorize"), devicePath, QString(), 0);
}

void BluetoothClient::handleAgentAuthorizeService(const QString &devicePath, const QString &uuid,
                                                  const QDBusMessage &msg)
{
    if (!acceptAgentCall(msg)) {
        rejectAgent(msg);
        return;
    }
    // The user has already trusted this device: do not ask again.
    if (deviceIsPairedTrusted(devicePath)
        || (devicePath == m_pairingPath && !m_pairingPath.isEmpty() && btIsAudioService(uuid))) {
        QDBusConnection::systemBus().send(msg.createReply());
        return;
    }
    if (devicePath != m_pairingPath || hasPendingReply()) {
        rejectAgent(msg);
        return;
    }
    holdAgent(msg, QStringLiteral("authorize"), devicePath, QString(), 0);
}

void BluetoothClient::handleAgentCancel(const QDBusMessage &msg)
{
    if (!acceptAgentCall(msg))
        return;
    replyAgentError(QStringLiteral("org.bluez.Error.Canceled"));
    clearRequest();
    clearPairing();
    scheduleRefresh();
}

void BluetoothClient::registerAgent(const std::function<void(bool)> &done)
{
    if (m_agentRegistered) {
        if (done)
            done(true);
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    if (m_bluezOwner.isEmpty() || !bus.isConnected()) {
        if (done)
            done(false);
        return;
    }

    if (!m_agent)
        m_agent = new BluetoothAgent(this, this);

    if (!m_agentExported) {
        if (!bus.registerObject(kAgentPath, m_agent, QDBusConnection::ExportAllSlots)) {
            if (done)
                done(false);
            return;
        }
        m_agentExported = true;
    }

    QDBusMessage msg = methodCall(kBluezRoot, kAgentMgrIface, QStringLiteral("RegisterAgent"));
    msg << QDBusObjectPath(kAgentPath) << QStringLiteral("KeyboardDisplay");

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, done](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError()
            && reply.error().name() != QLatin1String("org.bluez.Error.AlreadyExists")) {
            m_agentRegistered = false;
            if (done)
                done(false);
            return;
        }
        m_agentRegistered = true;
        if (done)
            done(true);
    });
}

void BluetoothClient::unregisterAgent()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;

    if (m_agentRegistered) {
        QDBusMessage msg = methodCall(kBluezRoot, kAgentMgrIface,
                                      QStringLiteral("UnregisterAgent"));
        msg << QDBusObjectPath(kAgentPath);
        bus.call(msg, QDBus::NoBlock);
        m_agentRegistered = false;
    }
    if (m_agentExported) {
        bus.unregisterObject(kAgentPath);
        m_agentExported = false;
    }
}

BluetoothAgent::BluetoothAgent(BluetoothClient *client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
}

void BluetoothAgent::Release()
{
    m_client->handleAgentRelease(message());
}

QString BluetoothAgent::RequestPinCode(const QDBusObjectPath &device)
{
    setDelayedReply(true);
    m_client->handleAgentPin(device.path(), message());
    return QString();
}

void BluetoothAgent::DisplayPinCode(const QDBusObjectPath &device, const QString &pincode)
{
    m_client->handleAgentDisplayPin(device.path(), pincode, message());
}

uint BluetoothAgent::RequestPasskey(const QDBusObjectPath &device)
{
    setDelayedReply(true);
    m_client->handleAgentPasskey(device.path(), message());
    return 0;
}

void BluetoothAgent::DisplayPasskey(const QDBusObjectPath &device, uint passkey, quint16 entered)
{
    m_client->handleAgentDisplayPasskey(device.path(), passkey, uint(entered), message());
}

void BluetoothAgent::RequestConfirmation(const QDBusObjectPath &device, uint passkey)
{
    setDelayedReply(true);
    m_client->handleAgentConfirm(device.path(), passkey, message());
}

void BluetoothAgent::RequestAuthorization(const QDBusObjectPath &device)
{
    setDelayedReply(true);
    m_client->handleAgentAuthorize(device.path(), message());
}

void BluetoothAgent::AuthorizeService(const QDBusObjectPath &device, const QString &uuid)
{
    setDelayedReply(true);
    m_client->handleAgentAuthorizeService(device.path(), uuid, message());
}

void BluetoothAgent::Cancel()
{
    m_client->handleAgentCancel(message());
}

} // namespace konsolosnet
