#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class AppHost : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    Q_PROPERTY(QVariantList inProcessApps READ inProcessApps NOTIFY inProcessAppsChanged)
    Q_PROPERTY(QStringList history READ history NOTIFY historyChanged)

public:
    explicit AppHost(QObject *parent = nullptr);

    QVariantList apps() const { return m_apps; }
    QVariantList inProcessApps() const;
    QStringList history() const { return m_history; }

    Q_INVOKABLE QVariantMap app(int number) const;
    Q_INVOKABLE QVariantMap appById(const QString &id) const;
    Q_INVOKABLE QVariantMap appByKey(const QString &appKey) const;
    Q_INVOKABLE QString idForAppKey(const QString &appKey) const;
    Q_INVOKABLE QString titleFor(const QString &id) const;
    Q_INVOKABLE void noteShown(const QString &id);
    Q_INVOKABLE QString lastAppId(const QString &excludeId = QString()) const;
    Q_INVOKABLE void setStatus(const QString &id, const QString &status);
    Q_INVOKABLE void setTabs(const QString &id, const QVariantList &tabs);

signals:
    void appsChanged();
    // The set of in-process apps is fixed at construction. State and tab updates have a
    // signal of their own, so that they do not create the Loaders again.
    void inProcessAppsChanged();
    void historyChanged();

private:
    int indexFor(const QString &id) const;
    void update(const QString &id, const QString &key, const QVariant &value);

    QVariantList m_apps;
    QStringList m_history;
};
