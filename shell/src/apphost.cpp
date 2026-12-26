#include "apphost.h"

namespace {

QVariantMap makeEntry(int number, const QString &id, const QString &title, const QString &kind,
                      const QString &appKey, const QString &command, const QString &color,
                      const QString &status, const QString &qmlUrl = QString())
{
    QVariantMap map;
    map.insert(QStringLiteral("number"), number);
    map.insert(QStringLiteral("id"), id);
    map.insert(QStringLiteral("title"), title);
    map.insert(QStringLiteral("kind"), kind);
    map.insert(QStringLiteral("appKey"), appKey);
    map.insert(QStringLiteral("command"), command);
    map.insert(QStringLiteral("color"), color);
    map.insert(QStringLiteral("qmlUrl"), qmlUrl);
    map.insert(QStringLiteral("status"), status);
    map.insert(QStringLiteral("tabs"), QVariantList());
    return map;
}

QVariantMap makeTerminalEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_TERM
    return makeEntry(1, QStringLiteral("terminal"), title, QStringLiteral("inProcess"),
                     QStringLiteral("terminal"), QString(), QStringLiteral("#F5A524"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/Terminal/qml/TerminalApp.qml"));
#else
    return makeEntry(1, QStringLiteral("terminal"), title, QStringLiteral("external"),
                     QStringLiteral("terminal"), QStringLiteral("konsolos-term"),
                     QStringLiteral("#F5A524"), status);
#endif
}

QVariantMap makeSshEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_SSH
    return makeEntry(2, QStringLiteral("ssh"), title, QStringLiteral("inProcess"),
                     QStringLiteral("ssh"), QString(), QStringLiteral("#58A6FF"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/Ssh/qml/SshApp.qml"));
#else
    return makeEntry(2, QStringLiteral("ssh"), title, QStringLiteral("external"),
                     QStringLiteral("ssh"), QStringLiteral("konsolos-term konsolos-ssh"),
                     QStringLiteral("#58A6FF"), status);
#endif
}

QVariantMap makeFilesEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_FILES
    return makeEntry(3, QStringLiteral("files"), title, QStringLiteral("inProcess"),
                     QStringLiteral("files"), QString(), QStringLiteral("#3FB950"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/Files/qml/FilesApp.qml"));
#else
    return makeEntry(3, QStringLiteral("files"), title, QStringLiteral("external"),
                     QStringLiteral("files"), QStringLiteral("konsolos-term mc"),
                     QStringLiteral("#3FB950"), status);
#endif
}

QVariantMap makeSystemEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_SYSMON
    return makeEntry(4, QStringLiteral("system"), title, QStringLiteral("inProcess"),
                     QStringLiteral("system"), QString(), QStringLiteral("#D2A8FF"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/System/qml/SystemApp.qml"));
#else
    return makeEntry(4, QStringLiteral("system"), title, QStringLiteral("external"),
                     QStringLiteral("system"), QStringLiteral("konsolos-term btop"),
                     QStringLiteral("#D2A8FF"), status);
#endif
}

QVariantMap makeNetworkEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_NETWORK
    return makeEntry(5, QStringLiteral("network"), title, QStringLiteral("inProcess"),
                     QStringLiteral("network"), QString(), QStringLiteral("#79C0FF"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/Network/qml/NetworkApp.qml"));
#else
    return makeEntry(5, QStringLiteral("network"), title, QStringLiteral("external"),
                     QStringLiteral("network"), QStringLiteral("konsolos-term nmtui"),
                     QStringLiteral("#79C0FF"), status);
#endif
}

QVariantMap makeMediaEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_MEDIA
    return makeEntry(7, QStringLiteral("media"), title, QStringLiteral("inProcess"),
                     QStringLiteral("media"), QString(), QStringLiteral("#5EF2D6"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/Media/qml/MediaApp.qml"));
#else
    return {};
#endif
}

QVariantMap makePinsEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_PINS
    return makeEntry(8, QStringLiteral("pins"), title, QStringLiteral("inProcess"),
                     QStringLiteral("pins"), QString(), QStringLiteral("#FFA657"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/Pins/qml/PinsApp.qml"));
#else
    return {};
#endif
}

QVariantMap makeStoreEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_STORE
    return makeEntry(10, QStringLiteral("store"), title, QStringLiteral("inProcess"),
                     QStringLiteral("store"), QString(), QStringLiteral("#F778BA"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/Store/qml/StoreApp.qml"));
#else
    return {};
#endif
}

QVariantMap makeSettingsEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_SETTINGS
    return makeEntry(11, QStringLiteral("settings"), title, QStringLiteral("inProcess"),
                     QStringLiteral("settings"), QString(), QStringLiteral("#E3B341"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/Settings/qml/SettingsApp.qml"));
#else
    return {};
#endif
}

QVariantMap makeAppsEntry(const QString &title, const QString &status)
{
#ifdef KONSOLOS_HAVE_APPS
    return makeEntry(9, QStringLiteral("apps"), title, QStringLiteral("inProcess"),
                     QStringLiteral("apps"), QString(), QStringLiteral("#7EE29A"), status,
                     QStringLiteral("qrc:/qt/qml/Konsolos/Apps/qml/AppsApp.qml"));
#else
    return {};
#endif
}

} // namespace

AppHost::AppHost(QObject *parent)
    : QObject(parent)
{
    m_apps = QVariantList{
        makeEntry(0, QStringLiteral("home"), tr("Ana ekran"), QStringLiteral("home"),
                  QString(), QString(), QStringLiteral("#F5A524"), tr("ana ekran")),
        makeTerminalEntry(tr("Terminal"), tr("kabuk")),
        makeSshEntry(QStringLiteral("SSH"), QStringLiteral("~/.ssh/config")),
        makeFilesEntry(tr("Dosyalar"), tr("disk")),
        makeSystemEntry(tr("Sistem"), tr("işlemler, sıcaklık")),
        makeNetworkEntry(tr("Ağ"), tr("wifi, kablo, vpn")),
        makeEntry(6, QStringLiteral("console"), tr("Konsol"), QStringLiteral("external"),
                  QStringLiteral("retro"), QStringLiteral("konsolos-retro"),
                  QStringLiteral("#FF7B72"), tr("konsol")),
    };
    const QVariantMap media = makeMediaEntry(tr("Müzik"), tr("radyo, podcast"));
    if (!media.isEmpty())
        m_apps.append(media);
    const QVariantMap gpio = makePinsEntry(tr("Pinler"), tr("gpio"));
    if (!gpio.isEmpty())
        m_apps.append(gpio);
    const QVariantMap store = makeStoreEntry(tr("Mağaza"), tr("uygulama kur"));
    if (!store.isEmpty())
        m_apps.append(store);
    const QVariantMap settings = makeSettingsEntry(tr("Ayarlar"), tr("ekran, ses, tema"));
    if (!settings.isEmpty())
        m_apps.append(settings);
    const QVariantMap appList = makeAppsEntry(tr("Uygulamalar"), tr("topluluk"));
    if (!appList.isEmpty())
        m_apps.append(appList);
    m_history = QStringList{QStringLiteral("home")};
}

QVariantList AppHost::inProcessApps() const
{
    QVariantList out;
    for (const QVariant &value : m_apps) {
        const QVariantMap map = value.toMap();
        if (!map.value(QStringLiteral("qmlUrl")).toString().isEmpty())
            out.append(map);
    }
    return out;
}

int AppHost::indexFor(const QString &id) const
{
    for (int i = 0; i < m_apps.size(); ++i) {
        if (m_apps.at(i).toMap().value(QStringLiteral("id")).toString() == id)
            return i;
    }
    return -1;
}

QVariantMap AppHost::app(int number) const
{
    for (const QVariant &value : m_apps) {
        const QVariantMap map = value.toMap();
        if (map.value(QStringLiteral("number")).toInt() == number)
            return map;
    }
    return QVariantMap();
}

QVariantMap AppHost::appById(const QString &id) const
{
    const int i = indexFor(id);
    return i >= 0 ? m_apps.at(i).toMap() : QVariantMap();
}

QVariantMap AppHost::appByKey(const QString &appKey) const
{
    if (appKey.isEmpty())
        return QVariantMap();
    for (const QVariant &value : m_apps) {
        const QVariantMap map = value.toMap();
        if (map.value(QStringLiteral("appKey")).toString() == appKey)
            return map;
    }
    return QVariantMap();
}

QString AppHost::idForAppKey(const QString &appKey) const
{
    const QVariantMap map = appByKey(appKey);
    if (map.isEmpty())
        return appKey;
    return map.value(QStringLiteral("id")).toString();
}

QString AppHost::titleFor(const QString &id) const
{
    return appById(id).value(QStringLiteral("title")).toString();
}

void AppHost::noteShown(const QString &id)
{
    if (id.isEmpty())
        return;
    m_history.removeAll(id);
    m_history.prepend(id);
    while (m_history.size() > 8)
        m_history.removeLast();
    emit historyChanged();
}

QString AppHost::lastAppId(const QString &excludeId) const
{
    for (const QString &id : m_history) {
        if (id != excludeId)
            return id;
    }
    return QStringLiteral("home");
}

void AppHost::update(const QString &id, const QString &key, const QVariant &value)
{
    const int i = indexFor(id);
    if (i < 0)
        return;
    QVariantMap entry = m_apps.at(i).toMap();
    if (entry.value(key) == value)
        return;
    entry.insert(key, value);
    m_apps[i] = entry;
    // Refresh only the list view; the in-process Loaders must not be created again.
    emit appsChanged();
}

void AppHost::setStatus(const QString &id, const QString &status)
{
    update(id, QStringLiteral("status"), status);
}

void AppHost::setTabs(const QString &id, const QVariantList &tabs)
{
    update(id, QStringLiteral("tabs"), tabs);
}
