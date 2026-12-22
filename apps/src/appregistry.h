// Installed community apps and the install flow:
// inspect(package) → the permission screen shows `pending` → confirm() or
// cancel(). Apps live in ~/.local/share/konsolos/apps/<id>/, their data in
// ~/.local/share/konsolos/app-data/<id>/ (kept on update, removed on remove).
#pragma once

#include "manifest.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class AppRegistry : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    Q_PROPERTY(QVariantMap pending READ pending NOTIFY pendingChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QVariantList packages READ packages NOTIFY packagesChanged)

public:
    explicit AppRegistry(QObject *parent = nullptr);
    ~AppRegistry() override;

    // Root folders; KONSOLOS_APPS_DIR overrides the base for tests.
    static QString appsRoot();
    static QString dataRoot();
    static QString stagingRoot();
    // Folders searched for .kpk files on the device.
    static QStringList packageFolders();

    QVariantList apps() const { return m_apps; }
    QVariantMap pending() const { return m_pending; }
    QString lastError() const { return m_lastError; }
    QVariantList packages() const { return m_packages; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshPackages();
    Q_INVOKABLE bool inspect(const QString &kpkPath);
    Q_INVOKABLE bool confirm();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool remove(const QString &id);
    // Command line that starts an installed app.
    Q_INVOKABLE QString commandFor(const QString &id) const;

signals:
    void appsChanged();
    void pendingChanged();
    void lastErrorChanged();
    void packagesChanged();
    void installed(const QString &id);

private:
    void setError(const QString &e);
    void dropStaging();

    QVariantList m_apps;
    QVariantMap m_pending;
    QString m_stagingDir;
    QString m_lastError;
    QVariantList m_packages;
};
