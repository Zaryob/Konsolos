#pragma once

#include <QList>
#include <QProcessEnvironment>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

#include "smbshares.h"

class QProcess;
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
    bool windows = false;     // a shared folder of Windows (SMB); otherwise a server of SSH

    bool operator==(const NetMountEntry &other) const;
    QVariantMap toVariantMap() const;
};

// Mounts folders of other computers under ~/Network/<alias>: the servers of ~/.ssh/config with
// sshfs, and shared folders of Windows, which are kept here, with rclone.
class NetMounts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList servers READ servers NOTIFY serversChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    // Whether shared folders of Windows can be used, and whether one is being tried out now
    Q_PROPERTY(bool windowsAvailable READ windowsAvailable NOTIFY availableChanged)
    Q_PROPERTY(bool adding READ adding NOTIFY addingChanged)
    Q_PROPERTY(QString rootPath READ rootPath CONSTANT)

public:
    explicit NetMounts(QObject *parent = nullptr);
    NetMounts(const QString &home, const QString &mountInfoPath, QObject *parent = nullptr);
    ~NetMounts() override;

    QVariantList servers() const;
    int count() const { return int(m_entries.size()); }
    bool available() const { return m_available; }
    bool windowsAvailable() const { return !m_rclonePath.isEmpty() && !m_fusermountPath.isEmpty(); }
    bool adding() const { return m_adding; }
    QString rootPath() const { return m_root; }

    static bool isValidAlias(const QString &alias);
    static QString decodeMountField(const QString &field);
    static QStringList networkMountPoints(const QString &mountInfoPath = QString());
    static bool isUnderMount(const QString &path, const QStringList &mountPoints);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void mount(const QString &alias);
    Q_INVOKABLE void unmount(const QString &alias);
    // Tries the shared folder out; it is kept and opened only if it answers.
    Q_INVOKABLE void addShare(const QString &address, const QString &user, const QString &password);
    Q_INVOKABLE void removeShare(const QString &alias);
    Q_INVOKABLE bool isNetworkPath(const QString &path) const;
    Q_INVOKABLE QString mountPointFor(const QString &alias) const;

signals:
    void serversChanged();
    void countChanged();
    void availableChanged();
    void addingChanged();
    void shareAdded(bool ok, const QString &alias, const QString &message);
    void mountFinished(const QString &alias, bool ok, const QString &mountPoint,
                       const QString &message);
    void unmountFinished(const QString &alias, bool ok, const QString &message);

private:
    void rebuild();
    void setBusy(const QString &alias, bool busy);
    void refreshTools();
    bool ensureMountDir(const QString &path) const;
    QString prepareMountPoint(const QString &alias, QString *mountPoint) const;
    void runMount(QProcess *process, const QString &alias, const QString &mountPoint,
                  const std::function<QString(const QString &)> &errorText);

    using Checked = std::function<void(const QString &error, const QProcessEnvironment &environment)>;
    void checkShare(const SmbShare &share, const Checked &done);
    void mountShare(const SmbShare &share);
    void keepShare(SmbShare share);
    void setAdding(bool adding);
    const SmbShare *share(const QString &alias) const;
    QString resolvedMountInfoPath() const;

    ServerStore *m_store = nullptr;
    QString m_home;
    QString m_root;
    QString m_mountInfoPath;
    QString m_sshfsPath;
    QString m_fusermountPath;
    QString m_rclonePath;
    QString m_sharesFile;
    QList<SmbShare> m_shares;
    bool m_adding = false;
    QStringList m_mounts;
    QList<NetMountEntry> m_entries;
    QSet<QString> m_busy;
    bool m_available = false;
    bool m_initialized = false;
};

} // namespace konsolosfiles
