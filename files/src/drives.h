#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <QVariantList>

class QDBusObjectPath;

namespace pt35files {

struct DriveEntry {
    QString name;
    QString mountPoint;
    QString freeText;
    QString objectPath;
    QString drivePath;
    bool removable = false;
    bool isNew = false;

    bool operator==(const DriveEntry &other) const;
    QVariantMap toVariantMap() const;
};

class Drives : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList drives READ drives NOTIFY drivesChanged)
    Q_PROPERTY(int count READ count NOTIFY drivesChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
    explicit Drives(QObject *parent = nullptr);

    QVariantList drives() const;
    int count() const { return int(m_entries.size()); }
    bool available() const { return m_available; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void mount(const QString &objectPath);
    Q_INVOKABLE void unmount(const QString &objectPath);
    Q_INVOKABLE void eject(const QString &objectPath);

signals:
    void drivesChanged();
    void availableChanged();
    void mountFinished(const QString &objectPath, bool ok, const QString &mountPoint,
                       const QString &message);
    void unmountFinished(const QString &objectPath, bool ok, const QString &message);
    void ejectFinished(const QString &objectPath, bool ok, const QString &message);

private slots:
    void onInterfacesAdded(const QDBusObjectPath &path, const QVariantMap &interfaces);
    void onInterfacesRemoved(const QDBusObjectPath &path, const QStringList &interfaces);

private:
    void applyObjects(const QList<DriveEntry> &found);
    void scheduleRefresh();
    DriveEntry entryFor(const QString &objectPath) const;
    void powerOff(const QString &objectPath, const QString &drivePath);

    QList<DriveEntry> m_entries;
    QStringList m_seen;
    bool m_initialized = false;
    bool m_available = false;
    QTimer m_debounce;
};

} // namespace pt35files
