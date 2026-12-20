#include "serverlistmodel.h"

#include <QDateTime>
#include <QDir>
#include <QRegularExpression>
#include <QSet>

namespace {

QDateTime parseStamp(const QString &text)
{
    if (text.isEmpty())
        return QDateTime();
    QDateTime stamp = QDateTime::fromString(text, Qt::ISODateWithMs);
    if (!stamp.isValid())
        stamp = QDateTime::fromString(text, Qt::ISODate);
    if (!stamp.isValid())
        stamp = QDateTime::fromString(text, QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    return stamp;
}

QString stripOption(const QString &text)
{
    QString item = text.trimmed();
    if (item.startsWith(QLatin1String("-L")))
        item = item.mid(2).trimmed();
    else if (item.startsWith(QLatin1String("L ")))
        item = item.mid(1).trimmed();
    return item;
}

// "8080 localhost:80" -> "L 8080 → localhost:80"
QString forwardDisplay(const QString &raw)
{
    const QString text = stripOption(raw);
    if (text.isEmpty())
        return QString();
    const QStringList parts = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.size() >= 2)
        return QStringLiteral("L %1 → %2").arg(parts.at(0), parts.at(1));
    return QStringLiteral("L ") + text;
}

// "L 8080 → localhost:80", "8080 localhost:80", "8080:localhost:80"
QStringList parseForwards(const QString &text)
{
    QStringList out;
    static const QRegularExpression separators(QStringLiteral("[,;]"));
    const QStringList chunks = text.split(separators, Qt::SkipEmptyParts);
    for (const QString &chunk : chunks) {
        QString item = stripOption(chunk);
        item.replace(QStringLiteral("→"), QStringLiteral(" "));
        if (item.contains(QLatin1Char(':')) && !item.contains(QLatin1Char(' '))) {
            const qsizetype colon = item.indexOf(QLatin1Char(':'));
            item.replace(colon, 1, QLatin1Char(' '));
        }
        const QStringList parts = item.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (parts.size() < 2)
            continue;
        out.append(parts.at(0) + QLatin1Char(' ') + parts.at(1));
    }
    return out;
}

QString joinedForwards(const SshEntry &entry)
{
    QStringList out;
    for (const QString &raw : entry.localForwards) {
        const QString shown = forwardDisplay(raw);
        if (!shown.isEmpty())
            out.append(shown);
    }
    return out.join(QStringLiteral(", "));
}

} // namespace

ServerListModel::ServerListModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_store(new ServerStore(QString(), QString(), this))
    , m_reach(new Reachability(this))
{
    connect(m_store, &ServerStore::changed, this, &ServerListModel::reload);
    connect(m_reach, &Reachability::result, this, &ServerListModel::applyResult);
    reload();
}

int ServerListModel::count() const
{
    return m_rows.size();
}

int ServerListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_rows.size();
}

QVariant ServerListModel::data(const QModelIndex &index, int role) const
{
    const SshEntry *entry = rowEntry(index.row());
    if (!entry)
        return QVariant();

    switch (role) {
    case AliasRole:
        return entry->alias;
    case AddressRole:
        return addressOf(*entry);
    case GroupRole:
        return m_store->group(entry->alias);
    case AuthKindRole:
        return authKindOf(*entry);
    case IdentityFileRole:
        return entry->identityFile;
    case ProxyJumpRole:
        return entry->proxyJump;
    case ForwardsRole:
        return forwardsOf(*entry);
    case RemoteCommandRole:
        return entry->remoteCommand;
    case ReadOnlyRole:
        return entry->readOnly;
    case LastUsedRole:
        return lastUsedTextOf(m_store->lastUsed(entry->alias));
    case StateRole:
        return stateFor(entry->alias);
    case LatencyRole:
        return latencyFor(entry->alias);
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> ServerListModel::roleNames() const
{
    return {
        { AliasRole, QByteArrayLiteral("alias") },
        { AddressRole, QByteArrayLiteral("address") },
        { GroupRole, QByteArrayLiteral("group") },
        { AuthKindRole, QByteArrayLiteral("authKind") },
        { IdentityFileRole, QByteArrayLiteral("identityFile") },
        { ProxyJumpRole, QByteArrayLiteral("proxyJump") },
        { ForwardsRole, QByteArrayLiteral("forwards") },
        { RemoteCommandRole, QByteArrayLiteral("remoteCommand") },
        { ReadOnlyRole, QByteArrayLiteral("readOnly") },
        { LastUsedRole, QByteArrayLiteral("lastUsedText") },
        { StateRole, QByteArrayLiteral("state") },
        { LatencyRole, QByteArrayLiteral("latencyMs") },
    };
}

QString ServerListModel::group() const
{
    return m_group;
}

void ServerListModel::setGroup(const QString &group)
{
    if (m_group == group)
        return;
    m_group = group;
    emit groupChanged();
    rebuild();
}

QString ServerListModel::search() const
{
    return m_search;
}

void ServerListModel::setSearch(const QString &search)
{
    if (m_search == search)
        return;
    m_search = search;
    emit searchChanged();
    rebuild();
}

bool ServerListModel::active() const
{
    return m_active;
}

void ServerListModel::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    emit activeChanged();
    if (m_active) {
        m_reach->setEntries(m_entries);
        m_reach->start(30000);
        m_reach->probeAll();
    } else {
        m_reach->stop();
    }
}

QVariantList ServerListModel::groups() const
{
    QVariantList out;
    QVariantMap all;
    all.insert(QStringLiteral("name"), tr("Tümü"));
    all.insert(QStringLiteral("count"), int(m_entries.size()));
    out.append(all);

    QHash<QString, int> counts;
    for (const SshEntry &entry : m_entries) {
        const QString name = m_store->group(entry.alias);
        if (name.isEmpty())
            continue;
        counts[name] += 1;
    }

    QStringList names = counts.keys();
    names.sort(Qt::CaseInsensitive);
    for (const QString &name : names) {
        QVariantMap item;
        item.insert(QStringLiteral("name"), name);
        item.insert(QStringLiteral("count"), counts.value(name));
        out.append(item);
    }
    return out;
}

QVariantList ServerListModel::recent() const
{
    struct Row
    {
        QString alias;
        QDateTime stamp;
        QString text;
    };

    QList<Row> rows;
    for (const SshEntry &entry : m_entries) {
        const QString raw = m_store->lastUsed(entry.alias);
        const QDateTime stamp = parseStamp(raw);
        if (!stamp.isValid())
            continue;
        rows.append({ entry.alias, stamp, lastUsedTextOf(raw) });
    }

    std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        return a.stamp > b.stamp;
    });

    QVariantList out;
    const int limit = qMin(3, int(rows.size()));
    for (int i = 0; i < limit; ++i) {
        QVariantMap item;
        item.insert(QStringLiteral("alias"), rows.at(i).alias);
        item.insert(QStringLiteral("when"), rows.at(i).text);
        out.append(item);
    }
    return out;
}

QString ServerListModel::lastError() const
{
    return m_lastError;
}

QVariantMap ServerListModel::get(int row) const
{
    const SshEntry *entry = rowEntry(row);
    if (!entry)
        return QVariantMap();

    QVariantMap map;
    map.insert(QStringLiteral("alias"), entry->alias);
    map.insert(QStringLiteral("hostName"), entry->hostName);
    map.insert(QStringLiteral("user"), entry->user);
    map.insert(QStringLiteral("port"), entry->port > 0 ? entry->port : 22);
    map.insert(QStringLiteral("group"), m_store->group(entry->alias));
    map.insert(QStringLiteral("identityFile"), entry->identityFile);
    map.insert(QStringLiteral("identityAgent"), entry->identityAgent);
    map.insert(QStringLiteral("proxyJump"), entry->proxyJump);
    map.insert(QStringLiteral("remoteCommand"), entry->remoteCommand);
    map.insert(QStringLiteral("forwards"), joinedForwards(*entry));
    map.insert(QStringLiteral("readOnly"), entry->readOnly);
    map.insert(QStringLiteral("address"), addressOf(*entry));
    map.insert(QStringLiteral("authKind"), authKindOf(*entry));
    map.insert(QStringLiteral("lastUsedText"), lastUsedTextOf(m_store->lastUsed(entry->alias)));
    map.insert(QStringLiteral("state"), stateFor(entry->alias));
    map.insert(QStringLiteral("latencyMs"), latencyFor(entry->alias));
    return map;
}

bool ServerListModel::save(const QVariantMap &form, const QString &oldAlias)
{
    SshEntry entry;
    entry.alias = form.value(QStringLiteral("alias")).toString().trimmed();
    entry.hostName = form.value(QStringLiteral("hostName")).toString().trimmed();
    entry.user = form.value(QStringLiteral("user")).toString().trimmed();
    entry.port = form.value(QStringLiteral("port")).toInt();
    if (entry.port == 22)
        entry.port = 0;
    entry.identityFile = form.value(QStringLiteral("identityFile")).toString().trimmed();
    entry.identityAgent = form.value(QStringLiteral("identityAgent")).toString().trimmed();
    entry.proxyJump = form.value(QStringLiteral("proxyJump")).toString().trimmed();
    entry.remoteCommand = form.value(QStringLiteral("remoteCommand")).toString().trimmed();
    entry.identitiesOnly = !entry.identityFile.isEmpty();
    entry.requestTty = !entry.remoteCommand.isEmpty();

    if (form.contains(QStringLiteral("forwards")))
        entry.localForwards = parseForwards(form.value(QStringLiteral("forwards")).toString());
    else
        entry.localForwards = form.value(QStringLiteral("localForwards")).toStringList();

    if (!ServerStore::isValidAlias(entry.alias)) {
        setLastError(tr("Geçersiz sunucu adı"));
        return false;
    }
    if (entry.port != 0 && !ServerStore::isValidPort(entry.port)) {
        setLastError(tr("Geçersiz port"));
        return false;
    }
    if (entry.hostName.isEmpty()) {
        setLastError(tr("Sunucu adresi boş olamaz"));
        return false;
    }

    if (!m_store->save(entry, oldAlias)) {
        const QString reason = m_store->lastError();
        setLastError(reason.isEmpty() ? tr("Kaydedilemedi") : reason);
        return false;
    }

    const QString group = form.value(QStringLiteral("group")).toString().trimmed();
    if (m_store->group(entry.alias) != group)
        m_store->setGroup(entry.alias, group);

    setLastError(QString());
    reload();
    return true;
}

bool ServerListModel::remove(const QString &alias)
{
    if (alias.isEmpty())
        return false;
    if (!m_store->remove(alias)) {
        const QString reason = m_store->lastError();
        setLastError(reason.isEmpty() ? tr("Sunucu silinemedi") : reason);
        return false;
    }
    m_states.remove(alias);
    m_latency.remove(alias);
    setLastError(QString());
    reload();
    return true;
}

void ServerListModel::touch(const QString &alias)
{
    if (alias.isEmpty())
        return;
    m_store->touch(alias);
    for (int row = 0; row < m_rows.size(); ++row) {
        const SshEntry *entry = rowEntry(row);
        if (entry && entry->alias == alias) {
            emit dataChanged(index(row), index(row), { LastUsedRole });
            break;
        }
    }
    emit recentChanged();
}

int ServerListModel::indexOfAlias(const QString &alias) const
{
    if (alias.isEmpty())
        return -1;
    for (int row = 0; row < m_rows.size(); ++row) {
        const SshEntry *entry = rowEntry(row);
        if (entry && entry->alias == alias)
            return row;
    }
    return -1;
}

QStringList ServerListModel::keyFiles() const
{
    QStringList out;
    const QDir dir(m_store->sshDirPath());
    const QStringList names = dir.entryList({ QStringLiteral("id_*") }, QDir::Files, QDir::Name);
    for (const QString &name : names) {
        if (name.endsWith(QLatin1String(".pub")))
            continue;
        out.append(QStringLiteral("~/.ssh/") + name);
    }
    return out;
}

QStringList ServerListModel::jumpHosts(const QString &excludeAlias) const
{
    QStringList out;
    for (const SshEntry &entry : m_entries) {
        if (entry.alias == excludeAlias)
            continue;
        out.append(entry.alias);
    }
    out.sort(Qt::CaseInsensitive);
    return out;
}

void ServerListModel::reload()
{
    m_entries = m_store->entries();

    QSet<QString> known;
    known.reserve(m_entries.size());
    for (const SshEntry &entry : m_entries)
        known.insert(entry.alias);

    for (auto it = m_states.begin(); it != m_states.end();) {
        if (known.contains(it.key()))
            ++it;
        else
            it = m_states.erase(it);
    }
    for (auto it = m_latency.begin(); it != m_latency.end();) {
        if (known.contains(it.key()))
            ++it;
        else
            it = m_latency.erase(it);
    }

    rebuild();
    emit groupsChanged();
    emit recentChanged();

    if (m_active) {
        m_reach->setEntries(m_entries);
        m_reach->probeAll();
    }
}

void ServerListModel::applyResult(const QString &alias, const QString &state, int latencyMs)
{
    m_states.insert(alias, state);
    m_latency.insert(alias, latencyMs);
    for (int row = 0; row < m_rows.size(); ++row) {
        const SshEntry *entry = rowEntry(row);
        if (entry && entry->alias == alias) {
            emit dataChanged(index(row), index(row), { StateRole, LatencyRole });
            return;
        }
    }
}

void ServerListModel::rebuild()
{
    beginResetModel();
    m_rows.clear();
    m_rows.reserve(m_entries.size());
    for (int i = 0; i < m_entries.size(); ++i) {
        if (matches(m_entries.at(i)))
            m_rows.append(i);
    }
    endResetModel();
    emit countChanged();
}

void ServerListModel::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;
    m_lastError = error;
    emit lastErrorChanged();
}

bool ServerListModel::matches(const SshEntry &entry) const
{
    if (!m_group.isEmpty() && m_store->group(entry.alias) != m_group)
        return false;
    const QString needle = m_search.trimmed();
    if (needle.isEmpty())
        return true;
    return entry.alias.contains(needle, Qt::CaseInsensitive)
        || entry.hostName.contains(needle, Qt::CaseInsensitive)
        || entry.user.contains(needle, Qt::CaseInsensitive);
}

const SshEntry *ServerListModel::rowEntry(int row) const
{
    if (row < 0 || row >= m_rows.size())
        return nullptr;
    const int source = m_rows.at(row);
    if (source < 0 || source >= m_entries.size())
        return nullptr;
    return &m_entries.at(source);
}

QString ServerListModel::stateFor(const QString &alias) const
{
    return m_states.value(alias, QStringLiteral("unknown"));
}

int ServerListModel::latencyFor(const QString &alias) const
{
    return m_latency.value(alias, -1);
}

QString ServerListModel::addressOf(const SshEntry &entry)
{
    const QString host = entry.hostName.isEmpty() ? entry.alias : entry.hostName;
    QString address = entry.user.isEmpty() ? host : entry.user + QLatin1Char('@') + host;
    if (entry.port > 0 && entry.port != 22)
        address += QLatin1Char(':') + QString::number(entry.port);
    return address;
}

QString ServerListModel::authKindOf(const SshEntry &entry)
{
    if (!entry.identityFile.isEmpty())
        return QStringLiteral("anahtar");
    if (!entry.identityAgent.isEmpty())
        return QStringLiteral("ajan");
    return QStringLiteral("parola");
}

QString ServerListModel::forwardsOf(const SshEntry &entry)
{
    return joinedForwards(entry);
}

QString ServerListModel::lastUsedTextOf(const QString &stamp)
{
    const QDateTime when = parseStamp(stamp);
    if (!when.isValid())
        return QString();

    const QDateTime now = QDateTime::currentDateTime();
    const qint64 seconds = when.secsTo(now);
    if (seconds < 60)
        return tr("şimdi");
    if (seconds < 3600)
        return tr("%n dk", "", int(seconds / 60));

    const qint64 days = when.date().daysTo(now.date());
    if (days == 0)
        return tr("%n sa", "", int(seconds / 3600));
    if (days == 1)
        return tr("dün");
    return tr("%n gün", "", int(days));
}
