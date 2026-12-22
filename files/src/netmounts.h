#pragma once

#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class ServerStore;

namespace konsolosfiles {

struct NetMountEntry
{
    QString alias;
    QString address;
    QString mountPoint;
    bool mounted = false;
    bool busy = false;
    bool canMount = false;

    bool operator==(const NetMountEntry &other) const;
    QVariantMap toVariantMap() const;
};

// Mounts the servers of ~/.ssh/config under ~/Network/<alias> with sshfs.
class NetMounts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList servers READ servers NOTIFY serversChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QString rootPath READ rootPath CONSTANT)

public:
    explicit NetMounts(QObject *parent = nullptr);
    NetMounts(const QString &home, const QString &mountInfoPath, QObject *parent = nullptr);
    ~NetMounts() override;

    QVariantList servers() const;
    int count() const { return int(m_entries.size()); }
    bool available() const { return m_available; }
    QString rootPath() const { return m_root; }

    static bool isValidAlias(const QString &alias);
    static QString decodeMountField(const QString &field);
    static QStringList sshfsMountPoints(const QString &mountInfoPath = QString());
    static bool isUnderMount(const QString &path, const QStringList &mountPoints);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void mount(const QString &alias);
    Q_INVOKABLE void unmount(const QString &alias);
    Q_INVOKABLE bool isNetworkPath(const QString &path) const;
    Q_INVOKABLE QString mountPointFor(const QString &alias) const;

signals:
    void serversChanged();
    void countChanged();
    void availableChanged();
    void mountFinished(const QString &alias, bool ok, const QString &mountPoint,
                       const QString &message);
    void unmountFinished(const QString &alias, bool ok, const QString &message);

private:
    void rebuild();
    void setBusy(const QString &alias, bool busy);
    void refreshTools();
    bool ensureMountDir(const QString &path) const;
    QString resolvedMountInfoPath() const;

    ServerStore *m_store = nullptr;
    QString m_home;
    QString m_root;
    QString m_mountInfoPath;
    QString m_sshfsPath;
    QString m_fusermountPath;
    QStringList m_mounts;
    QList<NetMountEntry> m_entries;
    QSet<QString> m_busy;
    bool m_available = false;
    bool m_initialized = false;
};

} // namespace konsolosfiles
