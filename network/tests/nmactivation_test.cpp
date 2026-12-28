// What NMClient says while a Wi-Fi network is being connected, against a small fake
// NetworkManager on a private bus (dbus-run-session, see CMakeLists.txt).
#include "nmclient.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QMap>
#include <QStringList>

#include <functional>

using namespace konsolosnet;

static int g_failures = 0;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            qWarning("FAIL %s:%d: %s", __FILE__, __LINE__, #cond);                   \
            ++g_failures;                                                            \
        }                                                                            \
    } while (0)

namespace {

const QString kDevice = QStringLiteral("/org/freedesktop/NetworkManager/Devices/1");
const QString kOldAp = QStringLiteral("/org/freedesktop/NetworkManager/AccessPoint/1");
const QString kNewAp = QStringLiteral("/org/freedesktop/NetworkManager/AccessPoint/2");
const QString kProfile = QStringLiteral("/org/freedesktop/NetworkManager/Settings/1");
const QString kAdded = QStringLiteral("/org/freedesktop/NetworkManager/Settings/2");
const QString kActivation = QStringLiteral("/org/freedesktop/NetworkManager/ActiveConnection/2");

class FakeManager : public QDBusVirtualObject
{
public:
    uint deviceState = 100;
    QString accessPoint = kOldAp;
    // State of the activation; 0 = the object does not exist.
    uint activationState = 0;
    QStringList deleted;

    QString introspect(const QString &) const override { return QString(); }

    bool handleMessage(const QDBusMessage &msg, const QDBusConnection &bus) override
    {
        const QString member = msg.member();
        const QVariantList args = msg.arguments();
        if (member == QLatin1String("GetDevices"))
            return bus.send(msg.createReply(paths({kDevice})));
        if (member == QLatin1String("GetAllAccessPoints"))
            return bus.send(msg.createReply(paths({kOldAp, kNewAp})));
        if (member == QLatin1String("ListConnections"))
            return bus.send(msg.createReply(paths({kProfile})));
        if (member == QLatin1String("GetSettings")) {
            NmSettings settings;
            settings[QStringLiteral("802-11-wireless")][QStringLiteral("ssid")] = QByteArray("saved-net");
            return bus.send(msg.createReply(QVariant::fromValue(settings)));
        }
        if (member == QLatin1String("Delete")) {
            deleted.append(msg.path());
            return bus.send(msg.createReply());
        }
        if (member == QLatin1String("ActivateConnection")) {
            activationState = 1;
            return bus.send(msg.createReply(QVariant::fromValue(QDBusObjectPath(kActivation))));
        }
        if (member == QLatin1String("AddAndActivateConnection")) {
            activationState = 1;
            return bus.send(msg.createReply({QVariant::fromValue(QDBusObjectPath(kAdded)),
                                             QVariant::fromValue(QDBusObjectPath(kActivation))}));
        }
        if (member != QLatin1String("Get") && member != QLatin1String("GetAll"))
            return false;

        const QVariantMap props = properties(msg.path());
        if (props.isEmpty())
            return bus.send(msg.createErrorReply(QStringLiteral("org.freedesktop.DBus.Error.UnknownMethod"),
                                                 QStringLiteral("Object does not exist")));
        if (member == QLatin1String("GetAll"))
            return bus.send(msg.createReply(props));
        return bus.send(msg.createReply(
            QVariant::fromValue(QDBusVariant(props.value(args.at(1).toString())))));
    }

    // As NetworkManager does it: the property first, then the signal of the device.
    void setDeviceState(QDBusConnection &bus, uint state)
    {
        const uint old = deviceState;
        deviceState = state;
        QDBusMessage signal = QDBusMessage::createSignal(
            kDevice, QStringLiteral("org.freedesktop.NetworkManager.Device"),
            QStringLiteral("StateChanged"));
        signal << state << old << 0u;
        bus.send(signal);
    }

private:
    static QVariant paths(const QStringList &list)
    {
        QList<QDBusObjectPath> out;
        for (const QString &path : list)
            out.append(QDBusObjectPath(path));
        return QVariant::fromValue(out);
    }

    QVariantMap properties(const QString &path) const
    {
        const QVariant none = QVariant::fromValue(QDBusObjectPath(QStringLiteral("/")));
        if (path == kDevice)
            return {{QStringLiteral("DeviceType"), 2u}, {QStringLiteral("Interface"), QStringLiteral("wlan0")},
                    {QStringLiteral("State"), deviceState}, {QStringLiteral("Ip4Config"), none},
                    {QStringLiteral("ActiveConnection"), none},
                    {QStringLiteral("ActiveAccessPoint"), QVariant::fromValue(QDBusObjectPath(accessPoint))}};
        if (path == kOldAp || path == kNewAp)
            return {{QStringLiteral("Ssid"), QByteArray(path == kOldAp ? "saved-net" : "new-net")},
                    {QStringLiteral("Strength"), QVariant::fromValue(uchar(path == kOldAp ? 80 : 60))},
                    {QStringLiteral("Frequency"), 2412u}, {QStringLiteral("Flags"), 1u},
                    {QStringLiteral("WpaFlags"), 0u}, {QStringLiteral("RsnFlags"), 0x108u}};
        if (path == kActivation && activationState != 0)
            return {{QStringLiteral("Id"), QStringLiteral("new-net")}, {QStringLiteral("State"), activationState}};
        if (path == QLatin1String("/org/freedesktop/NetworkManager"))
            return {{QStringLiteral("WirelessEnabled"), true}};
        return {};
    }
};

void spin(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

bool waitFor(const std::function<bool()> &done, int ms)
{
    QElapsedTimer clock;
    clock.start();
    while (!done() && clock.elapsed() < ms)
        spin(20);
    return done();
}

WifiNetwork find(const NMClient &client, const QString &ssid)
{
    for (const WifiNetwork &net : client.networks()) {
        if (net.ssid == ssid)
            return net;
    }
    return {};
}

} // namespace

int main(int argc, char **argv)
{
    // The private session bus of dbus-run-session plays the system bus.
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
    QCoreApplication app(argc, argv);
    qDBusRegisterMetaType<NmSettings>();

    QDBusConnection bus = QDBusConnection::connectToBus(QDBusConnection::SystemBus, QStringLiteral("fake"));
    FakeManager nm;
    if (!bus.registerVirtualObject(QStringLiteral("/org/freedesktop/NetworkManager"), &nm,
                                   QDBusConnection::SubPath)
        || !bus.registerService(QStringLiteral("org.freedesktop.NetworkManager"))) {
        qWarning("cannot run the fake NetworkManager, is this dbus-run-session?");
        return 1;
    }

    const QString saved = QStringLiteral("saved-net");
    const QString fresh = QStringLiteral("new-net");

    NMClient client;
    QList<bool> results;
    QObject::connect(&client, &NMClient::actionFinished, &app,
                     [&](bool ok, const QString &) { results.append(ok); });
    client.setActive(true);
    CHECK(waitFor([&] { return find(client, saved).active; }, 2000));

    // A new network. NetworkManager still has the old state right after the call.
    client.connectTo(fresh, QStringLiteral("test-password"), true);
    spin(1200);
    CHECK(results.isEmpty());

    // It names the access point as soon as it starts, long before there is a connection.
    nm.accessPoint = kNewAp;
    nm.setDeviceState(bus, 50);
    CHECK(waitFor([&] { return find(client, fresh).connecting; }, 1500));
    client.refreshAll();
    spin(700);
    CHECK(!find(client, fresh).active);
    CHECK(!find(client, saved).active);
    CHECK(results.isEmpty());

    // Asking for an address is not connected yet either.
    nm.setDeviceState(bus, 70);
    spin(700);
    CHECK(!find(client, fresh).active);
    CHECK(results.isEmpty());

    // The user leaves the network screen; the result still arrives.
    client.setActive(false);
    nm.activationState = 2;
    nm.setDeviceState(bus, 100);
    CHECK(waitFor([&] { return find(client, fresh).active; }, 1500));
    CHECK(!find(client, fresh).connecting);
    CHECK(waitFor([&] { return !results.isEmpty(); }, 1500));
    CHECK(results == QList<bool>{true});
    results.clear();
    client.setActive(true);

    // A wrong password: the activation goes away and the device is free again. The state
    // "failed" (120) is too short to be seen by asking twice a second.
    client.connectTo(fresh, QStringLiteral("wrong-password"), true);
    CHECK(waitFor([&] { return nm.activationState == 1; }, 1000));
    nm.setDeviceState(bus, 60);
    spin(700);
    CHECK(results.isEmpty());
    nm.activationState = 0;
    nm.accessPoint = QStringLiteral("/");
    nm.setDeviceState(bus, 120);
    nm.setDeviceState(bus, 30);
    CHECK(waitFor([&] { return !results.isEmpty(); }, 2000));
    CHECK(results == QList<bool>{false});
    CHECK(waitFor([&] { return nm.deleted.contains(kAdded); }, 1000));
    CHECK(!nm.deleted.contains(kProfile));
    CHECK(waitFor([&] { return !find(client, fresh).active && !find(client, fresh).connecting; }, 1500));

    // A slow network is waited for: NetworkManager needs up to 25 s for the password and
    // 45 s for the address, and says itself when it gives up.
    CHECK(NMClient::kActivationLimitMs > (25 + 45) * 1000);

    // One that never ends is given up in the end, and leaves no profile behind.
    results.clear();
    nm.deleted.clear();
    client.setActivationLimit(1500);
    client.connectTo(fresh, QStringLiteral("test-password"), true);
    nm.setDeviceState(bus, 70);
    spin(900);
    CHECK(results.isEmpty());
    CHECK(waitFor([&] { return !results.isEmpty(); }, 2500));
    CHECK(results == QList<bool>{false});
    CHECK(waitFor([&] { return nm.deleted.contains(kAdded); }, 1000));

    if (g_failures == 0)
        qInfo("net_activation: all checks passed");
    return g_failures == 0 ? 0 : 1;
}
