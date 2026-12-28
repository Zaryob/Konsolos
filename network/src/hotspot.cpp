#include "hotspot.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QRandomGenerator>

namespace konsolosnet {

namespace {

const QString kService = QStringLiteral("org.freedesktop.NetworkManager");
const QString kManager = QStringLiteral("/org/freedesktop/NetworkManager");
const QString kManagerIface = QStringLiteral("org.freedesktop.NetworkManager");
const QString kSettings = QStringLiteral("/org/freedesktop/NetworkManager/Settings");
const QString kSettingsIface = QStringLiteral("org.freedesktop.NetworkManager.Settings");
const QString kProfileIface = QStringLiteral("org.freedesktop.NetworkManager.Settings.Connection");
const QString kActiveIface = QStringLiteral("org.freedesktop.NetworkManager.Connection.Active");
const QString kDeviceIface = QStringLiteral("org.freedesktop.NetworkManager.Device");

constexpr int kWatchMs = 500;
constexpr int kLimitMs = 40000;

QString text(const char *key)
{
    return QCoreApplication::translate("Hotspot", key);
}

QString pathOf(const QDBusMessage &reply)
{
    return reply.arguments().isEmpty() ? QString() : reply.arguments().constFirst().value<QDBusObjectPath>().path();
}

} // namespace

QString hotspotProblem(const QString &ssid, const QString &password)
{
    const qsizetype length = ssid.toUtf8().size();
    if (ssid.trimmed().isEmpty())
        return text(QT_TRANSLATE_NOOP("Hotspot", "Ağ adını yazın"));
    if (length > 32)
        return text(QT_TRANSLATE_NOOP("Hotspot", "Ağ adı çok uzun"));
    if (password.size() < 8 || password.size() > 63)
        return text(QT_TRANSLATE_NOOP("Hotspot", "Parola 8 ile 63 karakter arasında olmalı"));
    for (const QChar c : password) {
        // The standard knows nothing else, and not every phone can type it.
        if (c.unicode() < 32 || c.unicode() > 126)
            return text(QT_TRANSLATE_NOOP("Hotspot", "Parolada Türkçe harf olamaz"));
    }
    return {};
}

QString hotspotPassword()
{
    static const QLatin1String letters("abcdefghkmnpqrstuvwxyz23456789");
    QString password;
    for (int i = 0; i < 10; ++i)
        password += letters.at(QRandomGenerator::system()->bounded(int(letters.size())));
    return password;
}

Hotspot::Hotspot(QObject *parent) : QObject(parent)
{
    qDBusRegisterMetaType<NmSettings>();
    m_watch.setInterval(kWatchMs);
    connect(&m_watch, &QTimer::timeout, this, &Hotspot::watch);
}

void Hotspot::call(const QString &path, const QString &interface, const QString &method,
                   const QVariantList &arguments, const Reply &reply)
{
    QDBusMessage message = QDBusMessage::createMethodCall(kService, path, interface, method);
    message.setArguments(arguments);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [reply](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        reply(inner->reply());
    });
}

void Hotspot::property(const QString &path, const QString &interface, const QString &name,
                       const std::function<void(const QVariant &)> &reply)
{
    call(path, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"), {interface, name},
         [reply](const QDBusMessage &message) {
             const bool ok = message.type() == QDBusMessage::ReplyMessage && !message.arguments().isEmpty();
             reply(ok ? message.arguments().constFirst().value<QDBusVariant>().variant() : QVariant());
         });
}

void Hotspot::done(bool ok, const QString &message)
{
    m_watch.stop();
    m_busy = false;
    emit changed();
    emit finished(ok, message);
}

// ---------- What there is ----------

void Hotspot::load()
{
    if (m_busy)
        return;
    call(kSettings, kSettingsIface, QStringLiteral("GetConnectionByUuid"), {kHotspotUuid},
         [this](const QDBusMessage &reply) {
             const QString path = reply.type() == QDBusMessage::ReplyMessage ? pathOf(reply) : QString();
             if (path.isEmpty()) {
                 m_profile.clear();
                 m_running = false;
                 emit changed();
                 return;
             }
             if (path != m_profile || m_ssid.isEmpty())
                 readProfile(path);
             m_profile = path;
             findActive();
         });
}

void Hotspot::readProfile(const QString &path)
{
    call(path, kProfileIface, QStringLiteral("GetSettings"), {}, [this](const QDBusMessage &reply) {
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
            return;
        const auto settings = qdbus_cast<NmSettings>(reply.arguments().constFirst());
        m_ssid = ssidToString(settings.value(QStringLiteral("802-11-wireless")).value(QStringLiteral("ssid")).toByteArray());
        emit changed();
    });
    call(path, kProfileIface, QStringLiteral("GetSecrets"), {QStringLiteral("802-11-wireless-security")},
         [this](const QDBusMessage &reply) {
             if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
                 return;
             const auto settings = qdbus_cast<NmSettings>(reply.arguments().constFirst());
             m_password = settings.value(QStringLiteral("802-11-wireless-security")).value(QStringLiteral("psk")).toString();
             emit changed();
         });
}

void Hotspot::findActive()
{
    property(kManager, kManagerIface, QStringLiteral("ActiveConnections"), [this](const QVariant &value) {
        const auto paths = qdbus_cast<QList<QDBusObjectPath>>(value);
        if (m_running && std::none_of(paths.begin(), paths.end(),
                                      [this](const QDBusObjectPath &p) { return p.path() == m_active; })) {
            m_running = false;
            m_active.clear();
            emit changed();
        }
        for (const QDBusObjectPath &path : paths) {
            property(path.path(), kActiveIface, QStringLiteral("Uuid"), [this, path](const QVariant &uuid) {
                if (uuid.toString() != kHotspotUuid || m_busy)
                    return;
                property(path.path(), kActiveIface, QStringLiteral("State"), [this, path](const QVariant &state) {
                    const bool running = state.toUInt() == 2;
                    if (m_busy || (running == m_running && path.path() == m_active))
                        return;
                    m_active = path.path();
                    m_running = running;
                    emit changed();
                });
            });
        }
    });
}

// ---------- On ----------

void Hotspot::start(const QString &device, const QString &ssid, const QString &password)
{
    if (m_busy)
        return;
    if (const QString problem = hotspotProblem(ssid, password); !problem.isEmpty()) {
        emit finished(false, problem);
        return;
    }
    if (device.isEmpty()) {
        emit finished(false, text(QT_TRANSLATE_NOOP("Hotspot", "Wi-Fi aygıtı bulunamadı")));
        return;
    }
    m_ssid = ssid.trimmed();
    m_password = password;
    m_deviceName = device;
    m_busy = true;
    m_waited = 0;
    emit changed();

    call(kManager, kManagerIface, QStringLiteral("GetDeviceByIpIface"), {device}, [this](const QDBusMessage &reply) {
        m_devicePath = reply.type() == QDBusMessage::ReplyMessage ? pathOf(reply) : QString();
        if (m_devicePath.isEmpty()) {
            done(false, text(QT_TRANSLATE_NOOP("Hotspot", "Wi-Fi aygıtı bulunamadı")));
            return;
        }
        // The network it is in now, for when the access point is turned off.
        property(m_devicePath, kDeviceIface, QStringLiteral("ActiveConnection"), [this](const QVariant &value) {
            const QString active = value.value<QDBusObjectPath>().path();
            m_before.clear();
            if (active.isEmpty() || active == QLatin1String("/")) {
                store();
                return;
            }
            property(active, kActiveIface, QStringLiteral("Connection"), [this](const QVariant &profile) {
                const QString path = profile.value<QDBusObjectPath>().path();
                if (path != m_profile)
                    m_before = path;
                store();
            });
        });
    });
}

void Hotspot::store()
{
    NmSettings settings;
    settings[QStringLiteral("connection")] = {
        {QStringLiteral("id"), kHotspotId}, {QStringLiteral("uuid"), kHotspotUuid},
        {QStringLiteral("type"), QStringLiteral("802-11-wireless")},
        // It must not take the place of the Wi-Fi network after a restart.
        {QStringLiteral("autoconnect"), false}};
    settings[QStringLiteral("802-11-wireless")] = {
        {QStringLiteral("ssid"), m_ssid.toUtf8()}, {QStringLiteral("mode"), QStringLiteral("ap")},
        // Every device knows 2.4 GHz, and it is allowed everywhere.
        {QStringLiteral("band"), QStringLiteral("bg")}};
    settings[QStringLiteral("802-11-wireless-security")] = {
        {QStringLiteral("key-mgmt"), QStringLiteral("wpa-psk")},
        {QStringLiteral("proto"), QStringList{QStringLiteral("rsn")}},
        {QStringLiteral("pairwise"), QStringList{QStringLiteral("ccmp")}},
        {QStringLiteral("group"), QStringList{QStringLiteral("ccmp")}},
        // 1: no protected management frames. With them the Wi-Fi chip of the Raspberry Pi turns
        // some phones away.
        {QStringLiteral("pmf"), 1},
        {QStringLiteral("psk"), m_password}};
    settings[QStringLiteral("ipv4")] = {{QStringLiteral("method"), QStringLiteral("shared")}};
    settings[QStringLiteral("ipv6")] = {{QStringLiteral("method"), QStringLiteral("disabled")}};
    const QVariant argument = QVariant::fromValue(settings);

    const Reply stored = [this](const QDBusMessage &reply) {
        if (reply.type() == QDBusMessage::ErrorMessage) {
            done(false, nmErrorText(QDBusError(reply)));
            return;
        }
        if (m_profile.isEmpty())
            m_profile = pathOf(reply);
        activate();
    };
    // Somebody may have removed the profile since it was read.
    call(kSettings, kSettingsIface, QStringLiteral("GetConnectionByUuid"), {kHotspotUuid},
         [this, argument, stored](const QDBusMessage &reply) {
             m_profile = reply.type() == QDBusMessage::ReplyMessage ? pathOf(reply) : QString();
             if (m_profile.isEmpty())
                 call(kSettings, kSettingsIface, QStringLiteral("AddConnection"), {argument}, stored);
             else
                 call(m_profile, kProfileIface, QStringLiteral("Update"), {argument}, stored);
         });
}

void Hotspot::activate()
{
    call(kManager, kManagerIface, QStringLiteral("ActivateConnection"),
         {QVariant::fromValue(QDBusObjectPath(m_profile)), QVariant::fromValue(QDBusObjectPath(m_devicePath)),
          QVariant::fromValue(QDBusObjectPath(QStringLiteral("/")))},
         [this](const QDBusMessage &reply) {
             if (reply.type() == QDBusMessage::ErrorMessage) {
                 done(false, nmErrorText(QDBusError(reply)));
                 return;
             }
             m_active = pathOf(reply);
             m_watch.start();
         });
}

void Hotspot::watch()
{
    m_waited += kWatchMs;
    property(m_active, kActiveIface, QStringLiteral("State"), [this](const QVariant &value) {
        if (!m_watch.isActive())
            return;
        const uint state = value.toUInt();   // 0: the object is gone, the activation failed
        if (state == 2) {
            m_running = true;
            done(true, text(QT_TRANSLATE_NOOP("Hotspot", "Erişim noktası açık: %1")).arg(m_ssid));
        } else if (state == 0 || state == 4 || m_waited > kLimitMs) {
            m_active.clear();
            done(false, text(QT_TRANSLATE_NOOP("Hotspot", "Erişim noktası açılamadı")));
        }
    });
}

// ---------- Off ----------

void Hotspot::stop()
{
    if (m_busy || m_active.isEmpty())
        return;
    m_busy = true;
    emit changed();
    call(kManager, kManagerIface, QStringLiteral("DeactivateConnection"), {QVariant::fromValue(QDBusObjectPath(m_active))},
         [this](const QDBusMessage &reply) {
             if (reply.type() == QDBusMessage::ErrorMessage) {
                 done(false, nmErrorText(QDBusError(reply)));
                 return;
             }
             m_running = false;
             m_active.clear();
             // Back into the network it was in; NetworkManager looks for one itself otherwise.
             if (!m_before.isEmpty() && !m_devicePath.isEmpty())
                 call(kManager, kManagerIface, QStringLiteral("ActivateConnection"),
                      {QVariant::fromValue(QDBusObjectPath(m_before)), QVariant::fromValue(QDBusObjectPath(m_devicePath)),
                       QVariant::fromValue(QDBusObjectPath(QStringLiteral("/")))},
                      [](const QDBusMessage &) {});
             m_before.clear();
             done(true, text(QT_TRANSLATE_NOOP("Hotspot", "Erişim noktası kapandı")));
         });
}

} // namespace konsolosnet
