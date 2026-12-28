// The access point against a small fake NetworkManager on a private bus: what is stored, what
// is asked for, and that the Wi-Fi network comes back.
#include "hotspot.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTimer>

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

const QString kRoot = QStringLiteral("/org/freedesktop/NetworkManager");
const QString kDevice = kRoot + QStringLiteral("/Devices/3");
const QString kHome = kRoot + QStringLiteral("/Settings/1");          // the Wi-Fi network at home
const QString kOwn = kRoot + QStringLiteral("/Settings/9");
const QString kHomeActive = kRoot + QStringLiteral("/ActiveConnection/1");
const QString kOwnActive = kRoot + QStringLiteral("/ActiveConnection/7");

QVariant object(const QString &path) { return QVariant::fromValue(QDBusObjectPath(path)); }

class FakeManager : public QDBusVirtualObject
{
public:
    NmSettings stored;              // empty: there is no profile yet
    int added = 0, updated = 0;
    QString active = kHomeActive;
    uint state = 0;                 // of our activation; 0: it does not exist
    bool refuses = false;
    QStringList activated;

    QString introspect(const QString &) const override { return QString(); }

    bool handleMessage(const QDBusMessage &msg, const QDBusConnection &bus) override
    {
        const QString member = msg.member();
        const QVariantList args = msg.arguments();
        const auto fail = [&](const char *name) {
            return bus.send(msg.createErrorReply(QLatin1String(name), QStringLiteral("no")));
        };
        if (member == QLatin1String("GetConnectionByUuid")) {
            if (stored.isEmpty() || args.at(0).toString() != kHotspotUuid)
                return fail("org.freedesktop.NetworkManager.Settings.InvalidConnection");
            return bus.send(msg.createReply(object(kOwn)));
        }
        if (member == QLatin1String("AddConnection") || member == QLatin1String("Update")) {
            if (refuses)
                return fail("org.freedesktop.DBus.Error.AccessDenied");
            stored = qdbus_cast<NmSettings>(args.at(0));
            member == QLatin1String("Update") ? ++updated : ++added;
            return bus.send(member == QLatin1String("Update") ? msg.createReply() : msg.createReply(object(kOwn)));
        }
        if (member == QLatin1String("GetSettings") || member == QLatin1String("GetSecrets")) {
            NmSettings out = stored;
            // As NetworkManager does it: the password only when asked for it.
            if (member == QLatin1String("GetSettings"))
                out[QStringLiteral("802-11-wireless-security")].remove(QStringLiteral("psk"));
            else
                out = {{QStringLiteral("802-11-wireless-security"),
                        {{QStringLiteral("psk"), stored[QStringLiteral("802-11-wireless-security")][QStringLiteral("psk")]}}}};
            return bus.send(msg.createReply(QVariant::fromValue(out)));
        }
        if (member == QLatin1String("GetDeviceByIpIface"))
            return args.at(0).toString() == QLatin1String("wlan0")
                       ? bus.send(msg.createReply(object(kDevice)))
                       : fail("org.freedesktop.NetworkManager.UnknownDevice");
        if (member == QLatin1String("ActivateConnection")) {
            const QString profile = args.at(0).value<QDBusObjectPath>().path();
            activated << profile;
            const bool own = profile == kOwn;
            active = own ? kOwnActive : kHomeActive;
            state = own ? 1 : 0;
            return bus.send(msg.createReply(object(active)));
        }
        if (member == QLatin1String("DeactivateConnection")) {
            active = QStringLiteral("/");
            state = 0;
            return bus.send(msg.createReply());
        }
        if (member != QLatin1String("Get"))
            return false;
        const QString name = args.at(1).toString();
        QVariant value;
        if (name == QLatin1String("ActiveConnections"))
            value = QVariant::fromValue(active == QLatin1String("/") ? QList<QDBusObjectPath>()
                                                                     : QList<QDBusObjectPath>{QDBusObjectPath(active)});
        else if (name == QLatin1String("ActiveConnection"))
            value = object(active);
        else if (name == QLatin1String("Connection"))
            value = object(msg.path() == kHomeActive ? kHome : kOwn);
        else if (name == QLatin1String("Uuid"))
            value = msg.path() == kOwnActive ? kHotspotUuid : QStringLiteral("another");
        else if (name == QLatin1String("State") && (msg.path() != kOwnActive || state != 0))
            value = msg.path() == kOwnActive ? state : 2u;
        if (!value.isValid())
            return fail("org.freedesktop.DBus.Error.UnknownMethod");
        return bus.send(msg.createReply(QVariant::fromValue(QDBusVariant(value))));
    }
};

bool waitFor(const std::function<bool()> &done, int ms)
{
    QElapsedTimer clock;
    clock.start();
    while (!done() && clock.elapsed() < ms) {
        QEventLoop loop;
        QTimer::singleShot(20, &loop, &QEventLoop::quit);
        loop.exec();
    }
    return done();
}

} // namespace

int main(int argc, char **argv)
{
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
    QCoreApplication app(argc, argv);

    // What a phone could not type or the standard does not allow
    CHECK(!hotspotProblem(QString(), QStringLiteral("long enough")).isEmpty());
    CHECK(!hotspotProblem(QStringLiteral("pocket"), QStringLiteral("short")).isEmpty());
    CHECK(!hotspotProblem(QStringLiteral("pocket"), QStringLiteral("şifreşifre")).isEmpty());
    CHECK(!hotspotProblem(QStringLiteral("pocket"), QString(64, QLatin1Char('a'))).isEmpty());
    CHECK(!hotspotProblem(QStringLiteral("ğğğğğğğğğğğğğğğğğ"), QStringLiteral("long enough")).isEmpty());
    CHECK(hotspotProblem(QStringLiteral("Cihazım"), QStringLiteral("long enough")).isEmpty());
    const QString made = hotspotPassword();
    CHECK(hotspotProblem(QStringLiteral("x"), made).isEmpty());
    CHECK(made != hotspotPassword());

    qDBusRegisterMetaType<NmSettings>();
    qDBusRegisterMetaType<QList<QDBusObjectPath>>();
    QDBusConnection bus = QDBusConnection::connectToBus(QDBusConnection::SystemBus, QStringLiteral("fake"));
    FakeManager nm;
    if (!bus.registerVirtualObject(kRoot, &nm, QDBusConnection::SubPath)
        || !bus.registerService(QStringLiteral("org.freedesktop.NetworkManager"))) {
        qWarning("cannot run the fake NetworkManager, is this dbus-run-session?");
        return 1;
    }

    Hotspot hotspot;
    QList<bool> results;
    QString last;
    QObject::connect(&hotspot, &Hotspot::finished, &app, [&](bool ok, const QString &message) {
        results.append(ok);
        last = message;
    });
    hotspot.load();
    waitFor([] { return false; }, 200);
    CHECK(!hotspot.running() && hotspot.ssid().isEmpty());

    // On, from the Wi-Fi network at home
    hotspot.start(QStringLiteral("wlan0"), QStringLiteral("Cihazım"), QStringLiteral("secret-word"));
    CHECK(hotspot.busy());
    CHECK(waitFor([&] { return nm.activated.contains(kOwn); }, 2000));
    waitFor([] { return false; }, 700);
    CHECK(results.isEmpty());        // not before NetworkManager says so
    nm.state = 2;
    CHECK(waitFor([&] { return results.size() == 1; }, 2000));
    CHECK(results == QList<bool>{true} && hotspot.running() && !hotspot.busy());
    CHECK(nm.added == 1 && nm.updated == 0);
    const auto value = [&](const char *group, const char *key) {
        return nm.stored.value(QLatin1String(group)).value(QLatin1String(key));
    };
    CHECK(value("802-11-wireless", "mode").toString() == QLatin1String("ap"));
    CHECK(value("802-11-wireless", "ssid").toByteArray() == QByteArray("Cihazım"));
    CHECK(value("802-11-wireless-security", "psk").toString() == QLatin1String("secret-word"));
    CHECK(value("802-11-wireless-security", "key-mgmt").toString() == QLatin1String("wpa-psk"));
    CHECK(value("ipv4", "method").toString() == QLatin1String("shared"));
    CHECK(value("connection", "uuid").toString() == kHotspotUuid);
    CHECK(value("connection", "autoconnect").toBool() == false && value("connection", "autoconnect").isValid());

    // Another window finds it running, with its name and password
    {
        Hotspot other;
        other.load();
        CHECK(waitFor([&] { return other.running() && !other.password().isEmpty(); }, 2000));
        CHECK(other.ssid() == QStringLiteral("Cihazım") && other.password() == QLatin1String("secret-word"));
    }

    // Off: back into the network it was in
    results.clear();
    hotspot.stop();
    CHECK(waitFor([&] { return results.size() == 1; }, 2000));
    CHECK(!hotspot.running());
    CHECK(waitFor([&] { return !nm.activated.isEmpty() && nm.activated.last() == kHome; }, 1000));

    // Again with another password: the same profile. This time the chip cannot do it.
    results.clear();
    hotspot.start(QStringLiteral("wlan0"), QStringLiteral("Cihazım"), QStringLiteral("another-word"));
    CHECK(waitFor([&] { return nm.activated.last() == kOwn; }, 2000));
    CHECK(nm.added == 1 && nm.updated == 1);
    CHECK(value("802-11-wireless-security", "psk").toString() == QLatin1String("another-word"));
    nm.state = 0;
    CHECK(waitFor([&] { return results.size() == 1; }, 2000));
    CHECK(results == QList<bool>{false} && !hotspot.running() && !hotspot.busy());

    // Not allowed, no such device, a bad password: said at once, and it can be tried again
    results.clear();
    nm.refuses = true;
    hotspot.start(QStringLiteral("wlan0"), QStringLiteral("Cihazım"), QStringLiteral("another-word"));
    CHECK(waitFor([&] { return results.size() == 1; }, 2000));
    CHECK(!results.first() && !hotspot.busy());
    nm.refuses = false;
    hotspot.start(QStringLiteral("wlan5"), QStringLiteral("Cihazım"), QStringLiteral("another-word"));
    CHECK(waitFor([&] { return results.size() == 2; }, 2000));
    hotspot.start(QStringLiteral("wlan0"), QStringLiteral("Cihazım"), QStringLiteral("short"));
    CHECK(results.size() == 3 && !hotspot.busy());
    CHECK(results == QList<bool>({false, false, false}));

    if (g_failures == 0)
        qInfo("net_hotspot: all checks passed");
    return g_failures == 0 ? 0 : 1;
}
