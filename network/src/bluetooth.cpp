#include "bluetooth.h"

#include <QtDBus>

#include <QCoreApplication>
#include <QDebug>
#include <QMetaType>
#include <QTimer>

#include <algorithm>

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
    if (!message.isEmpty())
        return message;
    return QCoreApplication::translate("BluetoothClient", "İşlem başarısız");
}

QString btIconName(const QString &icon)
{
    const QString lower = icon.toLower();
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
        qWarning("konsolosnet: sistem veri yolu yok, bluetooth okunamıyor");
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
                      SLOT(onPropertiesChanged(QString,QVariantMap,QStringList)));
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

    m_pairingPath = path;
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

        // Kendi iptalimizden gelen geç hata yeni bir eşleştirmeyi bozmaz.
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

void BluetoothClient::connectDevice(const QString &path)
{
    if (path.isEmpty())
        return;
    setBusy(path);
    QDBusMessage msg = methodCall(path, kDeviceIface, QStringLiteral("Connect"));
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(msg, kConnectTimeoutMs), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        setBusy(QString());
        QDBusPendingReply<> reply = *inner;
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
    // Kekemelik önleme: süre dolmadan gelen sinyaller zamanlayıcıyı yeniden başlatmaz.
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

        applyManagedObjects(adapterPath, list,
                            adapterProps.value(QStringLiteral("Powered")).toBool(),
                            adapterProps.value(QStringLiteral("Discovering")).toBool());
    });
}

void BluetoothClient::applyManagedObjects(const QString &adapterPath, const QVariantList &devices,
                                          bool powered, bool discovering)
{
    const QString name = adapterPath.section(QLatin1Char('/'), -1);
    setStatus(!adapterPath.isEmpty(), powered, discovering, name, adapterPath);

    if (m_devices != devices) {
        m_devices = devices;
        emit devicesChanged();
    }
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
    m_pairingPath.clear();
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
                                          const QStringList &invalidated)
{
    Q_UNUSED(changed)
    Q_UNUSED(invalidated)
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
    if (newOwner.isEmpty()) {
        if (!m_devices.isEmpty()) {
            m_devices.clear();
            emit devicesChanged();
        }
        setStatus(false, false, false, QString(), QString());
        replyAgentError(QStringLiteral("org.bluez.Error.Canceled"));
        clearRequest();
        clearPairing();
        m_agentRegistered = false;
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
    Q_UNUSED(uuid)
    if (!acceptAgentCall(msg)) {
        rejectAgent(msg);
        return;
    }
    // Kullanıcı bu cihaza daha önce güvendi: yeniden sorma.
    if (deviceIsPairedTrusted(devicePath)) {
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
