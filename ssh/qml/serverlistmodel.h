#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include "reachability.h"
#include "serverstore.h"

// Server list: filtering on top of ServerStore + Reachability, and the bridge to QML.
class ServerListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString group READ group WRITE setGroup NOTIFY groupChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupsChanged)
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    enum Role {
        AliasRole = Qt::UserRole + 1,
        AddressRole,
        GroupRole,
        AuthKindRole,
        IdentityFileRole,
        ProxyJumpRole,
        ForwardsRole,
        RemoteCommandRole,
        ReadOnlyRole,
        LastUsedRole,
        StateRole,
        LatencyRole
    };
    Q_ENUM(Role)

    explicit ServerListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    QString group() const;
    void setGroup(const QString &group);
    QString search() const;
    void setSearch(const QString &search);
    bool active() const;
    void setActive(bool active);
    QVariantList groups() const;
    QVariantList recent() const;
    QString lastError() const;

    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE bool save(const QVariantMap &form, const QString &oldAlias = QString());
    Q_INVOKABLE bool remove(const QString &alias);
    Q_INVOKABLE void touch(const QString &alias);
    Q_INVOKABLE int indexOfAlias(const QString &alias) const;
    Q_INVOKABLE QStringList keyFiles() const;
    Q_INVOKABLE QStringList jumpHosts(const QString &excludeAlias) const;

signals:
    void countChanged();
    void groupChanged();
    void searchChanged();
    void activeChanged();
    void groupsChanged();
    void recentChanged();
    void lastErrorChanged();

private slots:
    void reload();
    void applyResult(const QString &alias, const QString &state, int latencyMs);

private:
    void rebuild();
    void setLastError(const QString &error);
    bool matches(const SshEntry &entry) const;
    const SshEntry *rowEntry(int row) const;
    QString stateFor(const QString &alias) const;
    int latencyFor(const QString &alias) const;

    static QString addressOf(const SshEntry &entry);
    static QString authKindOf(const SshEntry &entry);
    static QString forwardsOf(const SshEntry &entry);
    static QString lastUsedTextOf(const QString &stamp);

    ServerStore *m_store = nullptr;
    Reachability *m_reach = nullptr;
    QList<SshEntry> m_entries;
    QList<int> m_rows;
    QHash<QString, QString> m_states;
    QHash<QString, int> m_latency;
    QString m_group;
    QString m_search;
    bool m_active = false;
    QString m_lastError;
};
