#include "serverstore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

namespace {

constexpr QFileDevice::Permissions kDirPerms =
    QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;
constexpr QFileDevice::Permissions kFilePerms =
    QFileDevice::ReadOwner | QFileDevice::WriteOwner;

bool ensureDir(const QString &path)
{
    const QFileInfo info(path);
    if (info.exists()) {
        return info.isDir();
    }
    if (!QDir().mkpath(path)) {
        return false;
    }
    QFile::setPermissions(path, kDirPerms);
    return true;
}

bool writeAtomic(const QString &path, const QByteArray &data, QFileDevice::Permissions perms)
{
    if (perms == QFileDevice::Permissions()) {
        perms = kFilePerms;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    if (file.write(data) != data.size()) {
        file.cancelWriting();
        return false;
    }
    file.setPermissions(perms);
    if (!file.commit()) {
        return false;
    }
    QFile::setPermissions(path, perms);
    return true;
}

const QRegularExpression &includePattern()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*Include\\s+config\\.d/\\*"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
    return re;
}

bool hasControlChar(const QString &value)
{
    for (const QChar ch : value) {
        const char16_t code = ch.unicode();
        if (code < 0x20 || code == 0x7f) {
            return true;
        }
    }
    return false;
}

bool hasQuoteChar(const QString &value)
{
    return value.contains(QLatin1Char('"')) || value.contains(QLatin1Char('\''));
}

// Single-word fields: no spaces, control characters, quotes or leading '-'.
bool isSafeToken(const QString &value)
{
    if (value.isEmpty()) {
        return true;
    }
    if (value.startsWith(QLatin1Char('-'))) {
        return false;
    }
    if (hasControlChar(value) || hasQuoteChar(value)) {
        return false;
    }
    for (const QChar ch : value) {
        if (ch.isSpace()) {
            return false;
        }
    }
    return true;
}

// Path values: spaces are allowed; double quotes and control characters are not.
bool isSafePath(const QString &value)
{
    if (value.isEmpty()) {
        return true;
    }
    if (value.contains(QLatin1Char('"'))) {
        return false;
    }
    return !hasControlChar(value);
}

bool isValidForward(const QString &value)
{
    static const QRegularExpression re(
        QStringLiteral("^(?:[^\\s:]+:)?\\d+\\s+[^\\s:]+:\\d+$"));
    return re.match(value).hasMatch();
}

} // namespace

ServerStore::ServerStore(const QString &home, const QString &configHome, QObject *parent)
    : QObject(parent)
    , m_home(home.isEmpty() ? QDir::homePath() : QDir(home).absolutePath())
{
    QString cfg = configHome;
    if (cfg.isEmpty()) {
        cfg = qEnvironmentVariable("KONSOLOS_CONFIG_HOME");
    }
    if (cfg.isEmpty()) {
        cfg = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    }
    if (cfg.isEmpty()) {
        cfg = m_home + QStringLiteral("/.config");
    }
    m_configDir = QDir(cfg + QStringLiteral("/konsolos")).absolutePath();

    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &) {
        reload();
        emit changed();
    });

    loadMeta();
    reload();
}

QString ServerStore::homePath() const
{
    return m_home;
}

QString ServerStore::sshDirPath() const
{
    return QDir(m_home).filePath(QStringLiteral(".ssh"));
}

QString ServerStore::konsolosDirPath() const
{
    return QDir(m_home).filePath(QStringLiteral(".ssh/config.d"));
}

QString ServerStore::sshConfigPath() const
{
    return QDir(m_home).filePath(QStringLiteral(".ssh/config"));
}

QString ServerStore::konsolosConfigPath() const
{
    return QDir(m_home).filePath(QStringLiteral(".ssh/config.d/konsolos.conf"));
}

QString ServerStore::configDirectory() const
{
    return m_configDir;
}

QString ServerStore::configFilePath() const
{
    return QDir(m_configDir).filePath(QStringLiteral("ssh.json"));
}

QString ServerStore::lastError() const
{
    return m_lastError;
}

QList<SshEntry> ServerStore::entries() const
{
    return m_entries;
}

SshEntry ServerStore::entry(const QString &alias) const
{
    return findEntry(alias);
}

SshEntry ServerStore::findEntry(const QString &alias) const
{
    for (const SshEntry &item : m_entries) {
        if (item.alias == alias) {
            return item;
        }
    }
    return {};
}

QList<SshEntry> ServerStore::editableEntries() const
{
    QList<SshEntry> out;
    for (const SshEntry &item : m_entries) {
        if (!item.readOnly) {
            out.append(item);
        }
    }
    return out;
}

bool ServerStore::isOwnedSource(const QString &source) const
{
    if (source.isEmpty()) {
        return false;
    }
    return QFileInfo(source).absoluteFilePath() == QFileInfo(konsolosConfigPath()).absoluteFilePath();
}

void ServerStore::reload()
{
    QList<SshEntry> loaded;

    QFile userConfig(sshConfigPath());
    if (userConfig.open(QIODevice::ReadOnly)) {
        const QString text = QString::fromUtf8(userConfig.readAll());
        userConfig.close();
        const QList<SshEntry> parsed = SshConfigFile::parse(text, sshConfigPath());
        for (SshEntry item : parsed) {
            item.readOnly = !isOwnedSource(item.source);
            loaded.append(item);
        }
    }

    QList<SshEntry> owned;
    QFile ownConfig(konsolosConfigPath());
    if (ownConfig.open(QIODevice::ReadOnly)) {
        const QString text = QString::fromUtf8(ownConfig.readAll());
        ownConfig.close();
        const QList<SshEntry> parsed = SshConfigFile::parse(text, konsolosConfigPath());
        for (SshEntry item : parsed) {
            item.readOnly = false;
            owned.append(item);
        }
    }

    QList<SshEntry> merged;
    QHash<QString, int> index;
    for (const SshEntry &item : loaded) {
        if (item.alias.isEmpty() || index.contains(item.alias)) {
            continue;
        }
        index.insert(item.alias, int(merged.size()));
        merged.append(item);
    }
    for (const SshEntry &item : owned) {
        if (item.alias.isEmpty()) {
            continue;
        }
        const auto it = index.constFind(item.alias);
        if (it != index.constEnd()) {
            merged[*it] = item;
        } else {
            index.insert(item.alias, int(merged.size()));
            merged.append(item);
        }
    }

    m_entries = merged;
    armWatcher();
}

void ServerStore::armWatcher()
{
    const QStringList watched = m_watcher->files();
    if (!watched.isEmpty()) {
        m_watcher->removePaths(watched);
    }

    QStringList paths;
    for (const QString &path : {sshConfigPath(), konsolosConfigPath()}) {
        if (QFileInfo::exists(path)) {
            paths.append(path);
        }
    }
    if (!paths.isEmpty()) {
        m_watcher->addPaths(paths);
    }
}

bool ServerStore::ensureDirs()
{
    if (!ensureDir(sshDirPath()) || !ensureDir(konsolosDirPath())) {
        m_lastError = tr("~/.ssh dizini oluşturulamadı");
        return false;
    }
    return true;
}

bool ServerStore::ensureInclude()
{
    if (!ensureDirs()) {
        return false;
    }

    const QString path = sshConfigPath();
    const QFileInfo info(path);

    if (!info.exists()) {
        if (!writeAtomic(path, QByteArrayLiteral("Include config.d/*\n"), kFilePerms)) {
            m_lastError = tr("~/.ssh/config oluşturulamadı");
            return false;
        }
        return true;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_lastError = tr("~/.ssh/config okunamadı");
        return false;
    }
    const QByteArray original = file.readAll();
    file.close();

    if (includePattern().match(QString::fromUtf8(original)).hasMatch()) {
        return true;
    }

    QByteArray merged = QByteArrayLiteral("Include config.d/*\n\n");
    merged += original;

    const QFileDevice::Permissions perms = QFile::permissions(path);
    if (!writeAtomic(path, merged, perms)) {
        m_lastError = tr("~/.ssh/config yazılamadı");
        return false;
    }
    return true;
}

bool ServerStore::writeKonsolos(const QList<SshEntry> &entries)
{
    if (!ensureInclude()) {
        return false;
    }
    const QByteArray data = SshConfigFile::serialize(entries).toUtf8();
    if (!writeAtomic(konsolosConfigPath(), data, kFilePerms)) {
        m_lastError = tr("konsolos.conf yazılamadı");
        return false;
    }
    return true;
}

bool ServerStore::save(const SshEntry &entry, const QString &oldAlias)
{
    m_lastError.clear();

    SshEntry stored = entry;
    stored.alias = stored.alias.trimmed();
    if (!isValidAlias(stored.alias)) {
        m_lastError = tr("Sunucu adı geçersiz");
        return false;
    }

    if (stored.port == 0) {
        stored.port = 22;
    }
    if (!isValidPort(stored.port)) {
        m_lastError = tr("Port 1 ile 65535 arasında olmalı");
        return false;
    }

    if (!isSafeToken(stored.hostName)) {
        m_lastError = tr("Sunucu adresi geçersiz karakter içeriyor");
        return false;
    }
    if (!isSafeToken(stored.user)) {
        m_lastError = tr("Kullanıcı adı geçersiz karakter içeriyor");
        return false;
    }
    if (!isSafeToken(stored.proxyJump)) {
        m_lastError = tr("Atlama sunucusu geçersiz karakter içeriyor");
        return false;
    }
    if (!isSafePath(stored.identityFile)) {
        m_lastError = tr("Kimlik dosyası yolu geçersiz");
        return false;
    }
    if (!isSafePath(stored.identityAgent)) {
        m_lastError = tr("Kimlik ajanı yolu geçersiz");
        return false;
    }
    if (hasControlChar(stored.remoteCommand)) {
        m_lastError = tr("Uzak komut tek satır olmalı");
        return false;
    }
    for (const QString &forward : stored.localForwards) {
        if (!forward.isEmpty() && !isValidForward(forward)) {
            m_lastError = tr("Yönlendirme biçimi geçersiz: %1").arg(forward);
            return false;
        }
    }

    const QString previous = oldAlias.trimmed();
    const SshEntry clash = findEntry(stored.alias);
    if (!clash.alias.isEmpty() && stored.alias != previous) {
        m_lastError = tr("Bu ad zaten kullanılıyor: %1").arg(stored.alias);
        return false;
    }
    if (!clash.alias.isEmpty() && clash.readOnly) {
        m_lastError = tr("Salt okunur sunucu düzenlenemez");
        return false;
    }
    if (!previous.isEmpty() && previous != stored.alias) {
        const SshEntry old = findEntry(previous);
        if (!old.alias.isEmpty() && old.readOnly) {
            m_lastError = tr("Salt okunur sunucu düzenlenemez");
            return false;
        }
    }

    stored.source = konsolosConfigPath();
    stored.readOnly = false;
    if (!stored.identityFile.isEmpty()) {
        stored.identitiesOnly = true;
    }
    if (!stored.remoteCommand.isEmpty()) {
        stored.requestTty = true;
    }
    stored.localForwards.removeAll(QString());

    QList<SshEntry> owned = editableEntries();
    int at = -1;
    if (!previous.isEmpty()) {
        for (int i = 0; i < owned.size(); ++i) {
            if (owned.at(i).alias == previous) {
                at = i;
                break;
            }
        }
    }
    if (at < 0) {
        for (int i = 0; i < owned.size(); ++i) {
            if (owned.at(i).alias == stored.alias) {
                at = i;
                break;
            }
        }
    }
    if (at >= 0) {
        owned[at] = stored;
    } else {
        owned.append(stored);
    }

    if (!writeKonsolos(owned)) {
        return false;
    }
    if (!previous.isEmpty() && previous != stored.alias) {
        moveMeta(previous, stored.alias);
    }

    reload();
    emit changed();
    return true;
}

bool ServerStore::remove(const QString &alias)
{
    m_lastError.clear();

    const SshEntry existing = findEntry(alias);
    if (existing.alias.isEmpty()) {
        m_lastError = tr("Sunucu bulunamadı");
        return false;
    }
    if (existing.readOnly) {
        m_lastError = tr("Salt okunur sunucu silinemez");
        return false;
    }

    QList<SshEntry> owned = editableEntries();
    owned.removeIf([&alias](const SshEntry &item) { return item.alias == alias; });

    if (!writeKonsolos(owned)) {
        return false;
    }
    if (m_meta.remove(alias) > 0) {
        saveMeta();
    }

    reload();
    emit changed();
    return true;
}

bool ServerStore::isValidAlias(const QString &alias)
{
    if (alias.isEmpty() || alias.size() > 64) {
        return false;
    }
    if (alias.startsWith(QLatin1Char('-'))) {
        return false;
    }
    static const QString forbidden = QStringLiteral("*?!#/\\\"'");
    for (const QChar ch : alias) {
        if (ch.isSpace() || ch.unicode() < 0x21 || forbidden.contains(ch)) {
            return false;
        }
    }
    return true;
}

bool ServerStore::isValidPort(int port)
{
    return port >= 1 && port <= 65535;
}

QString ServerStore::group(const QString &alias) const
{
    return m_meta.value(alias).value(QStringLiteral("group")).toString();
}

QString ServerStore::color(const QString &alias) const
{
    return m_meta.value(alias).value(QStringLiteral("color")).toString();
}

QString ServerStore::lastUsed(const QString &alias) const
{
    return m_meta.value(alias).value(QStringLiteral("lastUsed")).toString();
}

void ServerStore::setGroup(const QString &alias, const QString &group)
{
    QVariantMap meta = m_meta.value(alias);
    if (group.trimmed().isEmpty()) {
        meta.remove(QStringLiteral("group"));
    } else {
        meta.insert(QStringLiteral("group"), group.trimmed());
    }
    m_meta.insert(alias, meta);
    saveMeta();
    emit changed();
}

void ServerStore::setColor(const QString &alias, const QString &color)
{
    QVariantMap meta = m_meta.value(alias);
    if (color.isEmpty()) {
        meta.remove(QStringLiteral("color"));
    } else {
        meta.insert(QStringLiteral("color"), color);
    }
    m_meta.insert(alias, meta);
    saveMeta();
    emit changed();
}

void ServerStore::touch(const QString &alias)
{
    QVariantMap meta = m_meta.value(alias);
    meta.insert(QStringLiteral("lastUsed"),
                QDateTime::currentDateTime().toString(Qt::ISODate));
    m_meta.insert(alias, meta);
    saveMeta();
    emit changed();
}

QVariantList ServerStore::groups() const
{
    QHash<QString, int> counts;
    for (const SshEntry &item : m_entries) {
        const QString name = group(item.alias);
        if (!name.isEmpty()) {
            counts[name] += 1;
        }
    }

    QStringList names = counts.keys();
    std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) {
        return QString::localeAwareCompare(a, b) < 0;
    });

    QVariantList out;
    QVariantMap all;
    all.insert(QStringLiteral("name"), tr("Tümü"));
    all.insert(QStringLiteral("group"), QString());
    all.insert(QStringLiteral("count"), int(m_entries.size()));
    out.append(all);

    for (const QString &name : names) {
        QVariantMap item;
        item.insert(QStringLiteral("name"), name);
        item.insert(QStringLiteral("group"), name);
        item.insert(QStringLiteral("count"), counts.value(name));
        out.append(item);
    }
    return out;
}

QVariantList ServerStore::recent(int limit) const
{
    QList<QPair<QDateTime, QString>> items;
    for (const SshEntry &item : m_entries) {
        const QString iso = lastUsed(item.alias);
        if (iso.isEmpty()) {
            continue;
        }
        const QDateTime when = QDateTime::fromString(iso, Qt::ISODate);
        if (!when.isValid()) {
            continue;
        }
        items.append({when, item.alias});
    }

    std::sort(items.begin(), items.end(), [](const auto &a, const auto &b) {
        return a.first > b.first;
    });

    QVariantList out;
    const int count = qMin(int(items.size()), qMax(0, limit));
    for (int i = 0; i < count; ++i) {
        QVariantMap item;
        item.insert(QStringLiteral("alias"), items.at(i).second);
        item.insert(QStringLiteral("lastUsed"), items.at(i).first.toString(Qt::ISODate));
        out.append(item);
    }
    return out;
}

void ServerStore::loadMeta()
{
    m_meta.clear();

    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    const QJsonObject root = doc.object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        if (!it.value().isObject()) {
            continue;
        }
        m_meta.insert(it.key(), it.value().toObject().toVariantMap());
    }
}

bool ServerStore::saveMeta()
{
    if (!ensureDir(m_configDir)) {
        m_lastError = tr("ssh.json dizini oluşturulamadı");
        return false;
    }

    QJsonObject root;
    for (auto it = m_meta.constBegin(); it != m_meta.constEnd(); ++it) {
        root.insert(it.key(), QJsonObject::fromVariantMap(it.value()));
    }
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (!writeAtomic(configFilePath(), data, kFilePerms)) {
        m_lastError = tr("ssh.json yazılamadı");
        return false;
    }
    return true;
}

void ServerStore::moveMeta(const QString &from, const QString &to)
{
    if (from.isEmpty() || to.isEmpty() || from == to) {
        return;
    }
    const QVariantMap meta = m_meta.take(from);
    if (!meta.isEmpty()) {
        m_meta.insert(to, meta);
    }
    saveMeta();
}
