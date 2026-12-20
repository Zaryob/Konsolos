#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include "sshconfigfile.h"

class QFileSystemWatcher;

// ~/.ssh/config ve ~/.ssh/config.d/konsolos.conf dosyalarını birleştirir.
class ServerStore : public QObject
{
    Q_OBJECT

public:
    explicit ServerStore(const QString &home = QString(),
                         const QString &configHome = QString(),
                         QObject *parent = nullptr);

    QString homePath() const;
    QString sshDirPath() const;
    QString konsolosDirPath() const;
    QString sshConfigPath() const;
    QString konsolosConfigPath() const;
    QString configDirectory() const;
    QString configFilePath() const;
    QString lastError() const;

    QList<SshEntry> entries() const;
    SshEntry entry(const QString &alias) const;

    bool save(const SshEntry &entry, const QString &oldAlias = QString());
    bool remove(const QString &alias);
    bool ensureInclude();

    QString group(const QString &alias) const;
    QString color(const QString &alias) const;
    QString lastUsed(const QString &alias) const;

    void setGroup(const QString &alias, const QString &group);
    void setColor(const QString &alias, const QString &color);
    void touch(const QString &alias);

    QVariantList groups() const;
    QVariantList recent(int limit = 5) const;

    static bool isValidAlias(const QString &alias);
    static bool isValidPort(int port);

public slots:
    void reload();

signals:
    void changed();

private:
    SshEntry findEntry(const QString &alias) const;
    QList<SshEntry> editableEntries() const;
    bool isOwnedSource(const QString &source) const;
    bool ensureDirs();
    bool writeKonsolos(const QList<SshEntry> &entries);
    void loadMeta();
    bool saveMeta();
    void moveMeta(const QString &from, const QString &to);
    void armWatcher();

    QString m_home;
    QString m_configDir;
    QList<SshEntry> m_entries;
    QHash<QString, QVariantMap> m_meta;
    QFileSystemWatcher *m_watcher = nullptr;
    QString m_lastError;
};
