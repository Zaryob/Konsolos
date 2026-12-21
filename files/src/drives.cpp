#include "drives.h"

#include "dirmodel.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStorageInfo>

namespace konsolosfiles {
namespace {

const QString kService = QStringLiteral("org.freedesktop.UDisks2");
const QString kPath = QStringLiteral("/org/freedesktop/UDisks2");
const QString kObjectManager = QStringLiteral("org.freedesktop.DBus.ObjectManager");
const QString kBlock = QStringLiteral("org.freedesktop.UDisks2.Block");
const QString kFilesystem = QStringLiteral("org.freedesktop.UDisks2.Filesystem");
const QString kDrive = QStringLiteral("org.freedesktop.UDisks2.Drive");

QDBusMessage methodCall(const QString &path, const QString &interface, const QString &method)
{
    return QDBusMessage::createMethodCall(kService, path, interface, method);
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
        map.insert(key, value.variant());
        arg.endMapEntry();
    }
    arg.endMap();
    return map;
}

QStringList mountPointsFrom(const QVariant &value)
{
    QStringList out;
    if (!value.isValid())
        return out;

    const QDBusArgument arg = value.value<QDBusArgument>();
    arg.beginArray();
    while (!arg.atEnd()) {
        QByteArray item;
        arg >> item;
        const int nul = item.indexOf('\0');
        if (nul >= 0)
            item.truncate(nul);
        const QString text = QString::fromUtf8(item);
        if (!text.isEmpty())
            out.append(text);
    }
    arg.endArray();
    return out;
}

// Önyükleme bölümleri listede görünmez (/boot ve altındaki bağlama noktaları).
bool isBootMount(const QStringList &mountPoints)
{
    for (const QString &point : mountPoints) {
        if (point == QLatin1String("/boot") || point.startsWith(QLatin1String("/boot/")))
            return true;
    }
    return false;
}

QString mapError(const QDBusError &error)
{
    const QString name = error.name();
    if (name.contains(QLatin1String("NotAuthorized"))
        || name.contains(QLatin1String("polkit"), Qt::CaseInsensitive))
        return QCoreApplication::translate("Drives", "Yetki yok");
    if (name.contains(QLatin1String("Busy")) || name.contains(QLatin1String("DeviceBusy")))
        return QCoreApplication::translate("Drives", "Sürücü kullanımda");

    const QString message = error.message();
    return message.isEmpty() ? QCoreApplication::translate("Drives", "İşlem başarısız") : message;
}

QString freeTextFor(const QString &mountPoint)
{
    if (mountPoint.isEmpty())
        return QString();
    QStorageInfo storage(mountPoint);
    if (!storage.isValid() || !storage.isReady())
        return QString();
    return QCoreApplication::translate("Drives", "%1 boş").arg(formatSizeText(storage.bytesAvailable(), false));
}

QString labelForDevice(const QString &device)
{
    if (device.isEmpty())
        return QString();

    const QDir byLabel(QStringLiteral("/dev/disk/by-label"));
    if (byLabel.exists()) {
        const QFileInfoList links =
            byLabel.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System);
        const QString target = QFileInfo(device).canonicalFilePath();
        for (const QFileInfo &link : links) {
            if (link.canonicalFilePath() == target)
                return link.fileName();
        }
    }
    return QFileInfo(device).fileName();
}

DriveEntry rootEntry()
{
    QString device;
    QFile mounts(QStringLiteral("/proc/mounts"));
    if (mounts.open(QIODevice::ReadOnly)) {
        // /proc dosyalarında atEnd() hemen true döner; tamamı okunur.
        const QList<QByteArray> lines = mounts.readAll().split('\n');
        for (const QByteArray &line : lines) {
            const QList<QByteArray> parts = line.simplified().split(' ');
            if (parts.size() >= 2 && parts.at(1) == "/") {
                device = QString::fromUtf8(parts.at(0));
                break;
            }
        }
    }

    DriveEntry entry;
    entry.mountPoint = QStringLiteral("/");
    entry.removable = false;
    if (device.startsWith(QLatin1String("/dev/mmcblk")))
        entry.name = QCoreApplication::translate("Drives", "SD kart");
    else
        entry.name = labelForDevice(device);
    if (entry.name.isEmpty())
        entry.name = QCoreApplication::translate("Drives", "SD kart");
    entry.freeText = freeTextFor(entry.mountPoint);
    return entry;
}

QList<DriveEntry> parseManagedObjects(const QDBusMessage &msg)
{
    QList<DriveEntry> out;
    if (msg.type() == QDBusMessage::ErrorMessage || msg.arguments().isEmpty())
        return out;

    QHash<QString, QHash<QString, QVariantMap>> objects;
    QStringList order;

    const QDBusArgument arg = msg.arguments().at(0).value<QDBusArgument>();
    arg.beginMap();
    while (!arg.atEnd()) {
        arg.beginMapEntry();
        QDBusObjectPath objectPath;
        arg >> objectPath;

        QHash<QString, QVariantMap> interfaces;
        arg.beginMap();
        while (!arg.atEnd()) {
            arg.beginMapEntry();
            QString name;
            arg >> name;
            interfaces.insert(name, readDict(arg));
            arg.endMapEntry();
        }
        arg.endMap();
        arg.endMapEntry();

        const QString path = objectPath.path();
        if (!objects.contains(path))
            order.append(path);
        objects.insert(path, interfaces);
    }
    arg.endMap();

    for (const QString &path : order) {
        const QHash<QString, QVariantMap> interfaces = objects.value(path);
        const QVariantMap block = interfaces.value(kBlock);
        const QVariantMap filesystem = interfaces.value(kFilesystem);
        if (block.isEmpty() || filesystem.isEmpty())
            continue;
        if (block.value(QStringLiteral("HintIgnore")).toBool()
            || block.value(QStringLiteral("HintSystem")).toBool())
            continue;

        const QStringList mountPoints =
            mountPointsFrom(filesystem.value(QStringLiteral("MountPoints")));
        if (mountPoints.contains(QLatin1String("/")))
            continue;
        if (isBootMount(mountPoints))
            continue;

        const QString drivePath = block.value(QStringLiteral("Drive")).value<QDBusObjectPath>().path();
        const QVariantMap drive = objects.value(drivePath).value(kDrive);

        DriveEntry entry;
        entry.objectPath = path;
        entry.drivePath = drivePath;
        entry.mountPoint = mountPoints.isEmpty() ? QString() : mountPoints.first();

        QString name = block.value(QStringLiteral("IdLabel")).toString();
        if (name.isEmpty()) {
            const QString vendor = drive.value(QStringLiteral("Vendor")).toString().trimmed();
            const QString model = drive.value(QStringLiteral("Model")).toString().trimmed();
            name = (vendor + QLatin1Char(' ') + model).trimmed();
            if (name.isEmpty())
                name = block.value(QStringLiteral("Device")).toString();
            if (name.isEmpty())
                name = QFileInfo(path).fileName();
        }
        entry.name = name;
        entry.removable = drive.value(QStringLiteral("Removable")).toBool()
            || drive.value(QStringLiteral("MediaRemovable")).toBool()
            || drive.value(QStringLiteral("ConnectionBus")).toString() == QLatin1String("usb");
        entry.freeText = freeTextFor(entry.mountPoint);
        out.append(entry);
    }

    out.prepend(rootEntry());
    return out;
}

} // namespace

bool DriveEntry::operator==(const DriveEntry &other) const
{
    return name == other.name && mountPoint == other.mountPoint && freeText == other.freeText
        && objectPath == other.objectPath && drivePath == other.drivePath
        && removable == other.removable && isNew == other.isNew;
}

QVariantMap DriveEntry::toVariantMap() const
{
    QVariantMap map;
    map.insert(QStringLiteral("name"), name);
    map.insert(QStringLiteral("mountPoint"), mountPoint);
    map.insert(QStringLiteral("freeText"), freeText);
    map.insert(QStringLiteral("removable"), removable);
    map.insert(QStringLiteral("isNew"), isNew);
    map.insert(QStringLiteral("objectPath"), objectPath);
    map.insert(QStringLiteral("drivePath"), drivePath);
    map.insert(QStringLiteral("mounted"), !mountPoint.isEmpty());
    return map;
}

Drives::Drives(QObject *parent)
    : QObject(parent)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(250);
    connect(&m_debounce, &QTimer::timeout, this, &Drives::refresh);

    QDBusConnection bus = QDBusConnection::systemBus();
    m_available = bus.isConnected();
    if (m_available) {
        (void)bus.connect(kService, kPath, kObjectManager, QStringLiteral("InterfacesAdded"), this,
                          SLOT(onInterfacesAdded(QDBusMessage)));
        (void)bus.connect(kService, kPath, kObjectManager, QStringLiteral("InterfacesRemoved"),
                          this, SLOT(onInterfacesRemoved(QDBusObjectPath,QStringList)));
    }

    QTimer::singleShot(0, this, &Drives::refresh);
}

QVariantList Drives::drives() const
{
    QVariantList list;
    list.reserve(m_entries.size());
    for (const DriveEntry &entry : m_entries)
        list.append(entry.toVariantMap());
    return list;
}

void Drives::refresh()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    const bool connected = bus.isConnected();
    if (connected != m_available) {
        m_available = connected;
        emit availableChanged();
    }
    if (!connected)
        return;

    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(methodCall(kPath, kObjectManager, QStringLiteral("GetManagedObjects"))),
        this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        const QDBusMessage reply = inner->reply();
        if (reply.type() == QDBusMessage::ErrorMessage)
            return;
        applyObjects(parseManagedObjects(reply));
    });
}

void Drives::applyObjects(const QList<DriveEntry> &found)
{
    QList<DriveEntry> list = found;
    QStringList seen;
    for (DriveEntry &entry : list) {
        if (entry.objectPath.isEmpty())
            continue;
        entry.isNew = m_initialized && !m_seen.contains(entry.objectPath);
        seen.append(entry.objectPath);
    }
    m_seen = seen;

    const bool firstRun = !m_initialized;
    m_initialized = true;

    if (!firstRun && list == m_entries)
        return;

    m_entries = list;
    emit drivesChanged();
}

void Drives::scheduleRefresh()
{
    m_debounce.start();
}

void Drives::onInterfacesAdded(const QDBusMessage &message)
{
    Q_UNUSED(message)
    scheduleRefresh();
}

void Drives::onInterfacesRemoved(const QDBusObjectPath &path, const QStringList &interfaces)
{
    Q_UNUSED(path)
    Q_UNUSED(interfaces)
    scheduleRefresh();
}

DriveEntry Drives::entryFor(const QString &objectPath) const
{
    for (const DriveEntry &entry : m_entries) {
        if (entry.objectPath == objectPath)
            return entry;
    }
    return DriveEntry();
}

void Drives::mount(const QString &objectPath)
{
    if (objectPath.isEmpty()) {
        emit mountFinished(objectPath, false, QString(), QCoreApplication::translate("Drives", "Kök dosya sistemi bağlı"));
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit mountFinished(objectPath, false, QString(), QCoreApplication::translate("Drives", "Sistem veri yolu yok"));
        return;
    }

    QDBusMessage msg = methodCall(objectPath, kFilesystem, QStringLiteral("Mount"));
    msg << QVariant::fromValue(QVariantMap());

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, objectPath](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError()) {
            emit mountFinished(objectPath, false, QString(), mapError(reply.error()));
            return;
        }
        const QDBusMessage message = inner->reply();
        const QString mountPoint =
            message.arguments().isEmpty() ? QString() : message.arguments().at(0).toString();
        emit mountFinished(objectPath, true, mountPoint,
                           QCoreApplication::translate("Drives", "%1 bağlandı").arg(mountPoint));
        refresh();
    });
}

void Drives::unmount(const QString &objectPath)
{
    if (objectPath.isEmpty()) {
        emit unmountFinished(objectPath, false, QCoreApplication::translate("Drives", "Kök dosya sistemi bağlı"));
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit unmountFinished(objectPath, false, QCoreApplication::translate("Drives", "Sistem veri yolu yok"));
        return;
    }

    QDBusMessage msg = methodCall(objectPath, kFilesystem, QStringLiteral("Unmount"));
    msg << QVariant::fromValue(QVariantMap());

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, objectPath](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError()) {
            emit unmountFinished(objectPath, false, mapError(reply.error()));
            return;
        }
        emit unmountFinished(objectPath, true, QCoreApplication::translate("Drives", "Bağlantı kesildi"));
        refresh();
    });
}

void Drives::eject(const QString &objectPath)
{
    if (objectPath.isEmpty()) {
        emit ejectFinished(objectPath, false, QCoreApplication::translate("Drives", "Kök dosya sistemi çıkarılamaz"));
        return;
    }

    const DriveEntry entry = entryFor(objectPath);
    if (entry.objectPath.isEmpty()) {
        emit ejectFinished(objectPath, false, QCoreApplication::translate("Drives", "Sürücü bulunamadı"));
        return;
    }

    if (entry.mountPoint.isEmpty()) {
        powerOff(objectPath, entry.drivePath);
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit ejectFinished(objectPath, false, QCoreApplication::translate("Drives", "Sistem veri yolu yok"));
        return;
    }

    QDBusMessage msg = methodCall(objectPath, kFilesystem, QStringLiteral("Unmount"));
    msg << QVariant::fromValue(QVariantMap());

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, objectPath, drivePath = entry.drivePath](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError()) {
            emit ejectFinished(objectPath, false, mapError(reply.error()));
            return;
        }
        powerOff(objectPath, drivePath);
    });
}

void Drives::powerOff(const QString &objectPath, const QString &drivePath)
{
    if (drivePath.isEmpty()) {
        emit ejectFinished(objectPath, false, QCoreApplication::translate("Drives", "Sürücü bulunamadı"));
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    QDBusMessage msg = methodCall(drivePath, kDrive, QStringLiteral("PowerOff"));
    msg << QVariant::fromValue(QVariantMap());

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, objectPath, drivePath](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (!reply.isError()) {
            emit ejectFinished(objectPath, true, QCoreApplication::translate("Drives", "Sürücü çıkarıldı"));
            refresh();
            return;
        }

        QDBusConnection bus = QDBusConnection::systemBus();
        QDBusMessage ejectMsg = methodCall(drivePath, kDrive, QStringLiteral("Eject"));
        ejectMsg << QVariant::fromValue(QVariantMap());

        auto *fallback = new QDBusPendingCallWatcher(bus.asyncCall(ejectMsg), this);
        connect(fallback, &QDBusPendingCallWatcher::finished, this,
                [this, objectPath](QDBusPendingCallWatcher *second) {
            second->deleteLater();
            QDBusPendingReply<> ejectReply = *second;
            if (ejectReply.isError()) {
                emit ejectFinished(objectPath, false, mapError(ejectReply.error()));
                return;
            }
            emit ejectFinished(objectPath, true, QCoreApplication::translate("Drives", "Sürücü çıkarıldı"));
            refresh();
        });
    });
}

} // namespace konsolosfiles
