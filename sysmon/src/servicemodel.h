#pragma once

#include <QAbstractListModel>
#include <QDBusError>
#include <QDBusPendingCall>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

class QDBusPendingCallWatcher;

namespace konsolossysmon {

// D-Bus içermeyen saf yardımcılar; birim testleri yalnız bunları çağırır.
QString unitNameFromPath(const QString &path);
QString serviceStateText(const QString &activeState, const QString &subState);
QString serviceStateKind(const QString &activeState, const QString &subState);
bool isNoiseUnit(const QString &name);
bool isServiceUnitType(const QString &name);
bool isManageableUnitName(const QString &name);
int serviceSortRank(const QString &kind);
bool serviceSortLess(const QString &kindA, const QString &nameA,
                     const QString &kindB, const QString &nameB);

class ServiceModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        DescriptionRole,
        StateRole,
        StateKindRole,
        EnabledRole,
        UnitRole
    };
    Q_ENUM(Roles)

    explicit ServiceModel(QObject *parent = nullptr);
    ~ServiceModel() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool active() const { return m_active; }
    void setActive(bool active);
    bool busy() const { return m_busy; }
    int count() const { return int(m_units.size()); }

    void setPrivilegedPrograms(const QString &sudoProgram, const QString &systemctlProgram);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void startStop(int row);
    Q_INVOKABLE void setEnabled(int row, bool enabled);
    Q_INVOKABLE QString journalCommand(int row) const;
    Q_INVOKABLE int indexOfUnit(const QString &unit) const;
    Q_INVOKABLE QVariantMap unitAt(int row) const;

signals:
    void activeChanged();
    void busyChanged();
    void countChanged();
    void message(const QString &text, bool error);

private:
    struct Unit {
        QString name;
        QString description;
        QString state;
        QString stateKind;
        bool enabled = false;
        QString unit;
    };
    struct RawUnit {
        QString name;
        QString description;
        QString activeState;
        QString subState;
    };

    void parseListUnits(QDBusPendingCallWatcher *watcher);
    void parseListUnitFiles(QDBusPendingCallWatcher *watcher);
    void completeRefresh();
    void rebuild();
    void watchUserCall(const QDBusPendingCall &call, const QString &okMessage);
    void handleError(const QDBusError &error);
    void setBusy(bool busy);
    void endUserCall();
    void startPrivilegedFallback(const QString &unit, const QString &displayName, bool enabled);

    bool m_active = false;
    bool m_busy = false;
    bool m_refreshPending = false;
    int m_pendingRefreshCalls = 0;
    int m_userCalls = 0;

    QString m_sudoProgram = QStringLiteral("sudo");
    QString m_systemctlProgram = QStringLiteral("systemctl");

    QTimer m_timer;
    QList<RawUnit> m_rawUnits;
    QHash<QString, QString> m_fileStates;
    QList<Unit> m_units;
};

} // namespace konsolossysmon
