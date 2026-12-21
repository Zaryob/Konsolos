#include "servicemodel.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QProcess>
#include <QRegularExpression>

#include <algorithm>

namespace konsolossysmon {

namespace {

const char *const kNoisePrefixes[] = {
    "systemd-", "getty@", "serial-getty@", "user@", "user-runtime-dir@",
    "modprobe@", "dbus-", "polkit", "rtkit", "plymouth-", "console-",
    "kmod-", "keyboard-setup", "ifupdown", "e2scrub", "fstrim",
    "man-db", "apt-daily", "dpkg-db-backup", "logrotate", "rpi-"
};

QString displayName(const QString &unit)
{
    if (unit.endsWith(QLatin1String(".service")))
        return unit.left(unit.size() - 8);
    return unit;
}

bool isAuthorisationError(const QDBusError &error)
{
    const QString name = error.name();
    return name == QLatin1String("org.freedesktop.DBus.Error.AccessDenied")
        || name == QLatin1String("org.freedesktop.DBus.Error.InteractiveAuthorizationRequired")
        || name == QLatin1String("org.freedesktop.PolicyKit1.Error.NotAuthorized")
        || name.contains(QLatin1String("polkit"), Qt::CaseInsensitive)
        || name.contains(QLatin1String("NotAuthorized"), Qt::CaseInsensitive);
}

} // namespace

QString unitNameFromPath(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    if (slash < 0)
        return path;
    return path.mid(slash + 1);
}

QString serviceStateKind(const QString &activeState, const QString &subState)
{
    if (activeState == QLatin1String("failed"))
        return QStringLiteral("failed");
    if (activeState == QLatin1String("activating")
        || activeState == QLatin1String("deactivating")
        || activeState == QLatin1String("reloading"))
        return QStringLiteral("busy");
    if (activeState == QLatin1String("active") && subState == QLatin1String("waiting"))
        return QStringLiteral("waiting");
    if (activeState == QLatin1String("active"))
        return QStringLiteral("running");
    return QStringLiteral("stopped");
}

QString serviceStateText(const QString &activeState, const QString &subState)
{
    const QString kind = serviceStateKind(activeState, subState);
    if (kind == QLatin1String("running"))
        return QCoreApplication::translate("ServiceModel", "çalışıyor");
    if (kind == QLatin1String("waiting"))
        return QCoreApplication::translate("ServiceModel", "sırada");
    if (kind == QLatin1String("failed"))
        return QCoreApplication::translate("ServiceModel", "hata");
    if (kind == QLatin1String("busy"))
        return QCoreApplication::translate("ServiceModel", "başlıyor");
    return QCoreApplication::translate("ServiceModel", "durdu");
}

bool isNoiseUnit(const QString &name)
{
    for (const char *prefix : kNoisePrefixes) {
        if (name.startsWith(QLatin1String(prefix)))
            return true;
    }
    return false;
}

bool isServiceUnitType(const QString &name)
{
    return name.endsWith(QLatin1String(".service"))
        || name.endsWith(QLatin1String(".timer"));
}

bool isManageableUnitName(const QString &name)
{
    static const QRegularExpression re(
        QStringLiteral("\\A[A-Za-z0-9@:_.\\-]+\\.(service|timer)\\z"));
    return re.match(name).hasMatch();
}

int serviceSortRank(const QString &kind)
{
    if (kind == QLatin1String("running") || kind == QLatin1String("busy"))
        return 0;
    if (kind == QLatin1String("waiting"))
        return 1;
    if (kind == QLatin1String("failed"))
        return 2;
    return 3;
}

bool serviceSortLess(const QString &kindA, const QString &nameA,
                     const QString &kindB, const QString &nameB)
{
    const int rankA = serviceSortRank(kindA);
    const int rankB = serviceSortRank(kindB);
    if (rankA != rankB)
        return rankA < rankB;
    return QString::compare(nameA, nameB, Qt::CaseInsensitive) < 0;
}

ServiceModel::ServiceModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_timer.setInterval(5000);
    connect(&m_timer, &QTimer::timeout, this, &ServiceModel::refresh);
}

ServiceModel::~ServiceModel() = default;

int ServiceModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_units.size());
}

QVariant ServiceModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_units.size())
        return QVariant();

    const Unit &u = m_units.at(index.row());
    switch (role) {
    case NameRole:
        return u.name;
    case DescriptionRole:
        return u.description;
    case StateRole:
        return u.state;
    case StateKindRole:
        return u.stateKind;
    case EnabledRole:
        return u.enabled;
    case UnitRole:
        return u.unit;
    default:
        break;
    }
    return QVariant();
}

QHash<int, QByteArray> ServiceModel::roleNames() const
{
    return {
        { NameRole, QByteArrayLiteral("name") },
        { DescriptionRole, QByteArrayLiteral("description") },
        { StateRole, QByteArrayLiteral("state") },
        { StateKindRole, QByteArrayLiteral("stateKind") },
        { EnabledRole, QByteArrayLiteral("enabled") },
        { UnitRole, QByteArrayLiteral("unit") }
    };
}

void ServiceModel::setActive(bool active)
{
    if (m_active == active)
        return;

    m_active = active;
    if (m_active) {
        refresh();
        m_timer.start();
    } else {
        m_timer.stop();
    }
    emit activeChanged();
}

void ServiceModel::setPrivilegedPrograms(const QString &sudoProgram, const QString &systemctlProgram)
{
    if (!sudoProgram.isEmpty())
        m_sudoProgram = sudoProgram;
    if (!systemctlProgram.isEmpty())
        m_systemctlProgram = systemctlProgram;
}

void ServiceModel::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void ServiceModel::refresh()
{
    if (!m_active || m_refreshPending)
        return;

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        qWarning("konsolossysmon: sistem veri yolu yok, servisler okunamıyor");
        return;
    }

    m_refreshPending = true;
    m_pendingRefreshCalls = 2;

    QDBusMessage unitsMsg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.systemd1"),
        QStringLiteral("/org/freedesktop/systemd1"),
        QStringLiteral("org.freedesktop.systemd1.Manager"),
        QStringLiteral("ListUnits"));
    auto *unitsWatcher = new QDBusPendingCallWatcher(bus.asyncCall(unitsMsg), this);
    connect(unitsWatcher, &QDBusPendingCallWatcher::finished,
            this, &ServiceModel::parseListUnits);

    QDBusMessage filesMsg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.systemd1"),
        QStringLiteral("/org/freedesktop/systemd1"),
        QStringLiteral("org.freedesktop.systemd1.Manager"),
        QStringLiteral("ListUnitFiles"));
    auto *filesWatcher = new QDBusPendingCallWatcher(bus.asyncCall(filesMsg), this);
    connect(filesWatcher, &QDBusPendingCallWatcher::finished,
            this, &ServiceModel::parseListUnitFiles);
}

void ServiceModel::parseListUnits(QDBusPendingCallWatcher *watcher)
{
    watcher->deleteLater();

    const QDBusMessage msg = watcher->reply();
    if (msg.type() == QDBusMessage::ErrorMessage) {
        qWarning("konsolossysmon: ListUnits hatası: %s", qPrintable(msg.errorMessage()));
        completeRefresh();
        return;
    }

    QList<RawUnit> units;
    const QDBusArgument arg = msg.arguments().value(0).value<QDBusArgument>();
    arg.beginArray();
    while (!arg.atEnd()) {
        QString name, description, loadState, activeState, subState, following;
        QDBusObjectPath path, jobPath;
        uint jobId = 0;
        QString jobType;

        arg.beginStructure();
        arg >> name >> description >> loadState >> activeState >> subState
            >> following >> path >> jobId >> jobType >> jobPath;
        arg.endStructure();

        if (loadState == QLatin1String("not-found"))
            continue;

        RawUnit raw;
        raw.name = unitNameFromPath(name);
        raw.description = description;
        raw.activeState = activeState;
        raw.subState = subState;
        units.append(raw);
    }
    arg.endArray();

    m_rawUnits = units;
    completeRefresh();
}

void ServiceModel::parseListUnitFiles(QDBusPendingCallWatcher *watcher)
{
    watcher->deleteLater();

    const QDBusMessage msg = watcher->reply();
    if (msg.type() == QDBusMessage::ErrorMessage) {
        qWarning("konsolossysmon: ListUnitFiles hatası: %s", qPrintable(msg.errorMessage()));
        completeRefresh();
        return;
    }

    QHash<QString, QString> states;
    const QDBusArgument arg = msg.arguments().value(0).value<QDBusArgument>();
    arg.beginArray();
    while (!arg.atEnd()) {
        QString path, state;
        arg.beginStructure();
        arg >> path >> state;
        arg.endStructure();

        // ListUnitFiles tam yol döndürür; eşlem birim adıyla tutulur.
        const QString unit = unitNameFromPath(path);
        if (unit.isEmpty())
            continue;
        // Her birim için ilk kayıt korunur: systemd önce /etc geçersiz kılmalarını listeler.
        if (!states.contains(unit))
            states.insert(unit, state);
    }
    arg.endArray();

    m_fileStates = states;
    completeRefresh();
}

void ServiceModel::completeRefresh()
{
    if (m_pendingRefreshCalls > 0)
        --m_pendingRefreshCalls;
    if (m_pendingRefreshCalls > 0)
        return;
    m_refreshPending = false;
    rebuild();
}

void ServiceModel::rebuild()
{
    QList<Unit> filtered;
    filtered.reserve(m_rawUnits.size());

    for (const RawUnit &raw : m_rawUnits) {
        const QString unit = unitNameFromPath(raw.name);
        if (!isServiceUnitType(unit))
            continue;
        if (isNoiseUnit(unit))
            continue;

        const QString fileState = m_fileStates.value(unit);
        const bool enabled = fileState == QLatin1String("enabled")
                          || fileState == QLatin1String("enabled-runtime");
        const bool active = raw.activeState != QLatin1String("inactive");
        if (!active && !enabled)
            continue;

        Unit u;
        u.name = displayName(unit);
        u.description = raw.description;
        u.state = serviceStateText(raw.activeState, raw.subState);
        u.stateKind = serviceStateKind(raw.activeState, raw.subState);
        u.enabled = enabled;
        u.unit = unit;
        filtered.append(u);
    }

    std::sort(filtered.begin(), filtered.end(), [](const Unit &a, const Unit &b) {
        return serviceSortLess(a.stateKind, a.name, b.stateKind, b.name);
    });

    if (m_units.size() == filtered.size()) {
        bool same = true;
        for (int i = 0; i < filtered.size(); ++i) {
            const Unit &a = m_units.at(i);
            const Unit &b = filtered.at(i);
            if (a.name != b.name || a.description != b.description
                || a.state != b.state || a.stateKind != b.stateKind
                || a.enabled != b.enabled || a.unit != b.unit) {
                same = false;
                break;
            }
        }
        if (same)
            return;
    }

    const int previousCount = int(m_units.size());
    beginResetModel();
    m_units = filtered;
    endResetModel();
    if (previousCount != int(m_units.size()))
        emit countChanged();
}

void ServiceModel::endUserCall()
{
    if (m_userCalls > 0)
        --m_userCalls;
    if (m_userCalls == 0)
        setBusy(false);
    refresh();
}

void ServiceModel::watchUserCall(const QDBusPendingCall &call, const QString &okMessage)
{
    m_userCalls++;
    if (m_userCalls == 1)
        setBusy(true);

    auto *watcher = new QDBusPendingCallWatcher(call, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, okMessage](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError())
            handleError(reply.error());
        else if (!okMessage.isEmpty())
            emit message(okMessage, false);

        endUserCall();
    });
}

void ServiceModel::startStop(int row)
{
    if (row < 0 || row >= m_units.size())
        return;

    const Unit u = m_units.at(row);
    const bool start = u.stateKind != QLatin1String("running")
                    && u.stateKind != QLatin1String("waiting")
                    && u.stateKind != QLatin1String("busy");

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit message(tr("Sistem veri yoluna bağlanılamadı"), true);
        return;
    }

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.systemd1"),
        QStringLiteral("/org/freedesktop/systemd1"),
        QStringLiteral("org.freedesktop.systemd1.Manager"),
        start ? QStringLiteral("StartUnit") : QStringLiteral("StopUnit"));
    msg << u.unit << QStringLiteral("replace");

    const QString ok = start ? tr("%1 başlatıldı").arg(u.name)
                             : tr("%1 durduruldu").arg(u.name);
    watchUserCall(bus.asyncCall(msg), ok);
}

void ServiceModel::startPrivilegedFallback(const QString &unit, const QString &displayName,
                                           bool enabled)
{
    if (!isManageableUnitName(unit)) {
        emit message(tr("Geçersiz birim adı: %1").arg(displayName), true);
        endUserCall();
        return;
    }

    auto *proc = new QProcess(this);
    proc->setProgram(m_sudoProgram);
    proc->setArguments({
        QStringLiteral("-n"),
        m_systemctlProgram,
        enabled ? QStringLiteral("enable") : QStringLiteral("disable"),
        QStringLiteral("--"),
        unit
    });

    connect(proc, &QProcess::errorOccurred, this,
            [this, proc, displayName, enabled](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        Q_UNUSED(displayName);
        Q_UNUSED(enabled);
        emit message(tr("%1 çalıştırılamadı").arg(m_sudoProgram), true);
        proc->deleteLater();
        endUserCall();
    });

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, unit, displayName, enabled](int exitCode, QProcess::ExitStatus status) {
        const QString err = QString::fromLocal8Bit(proc->readAllStandardError()).trimmed();
        proc->deleteLater();

        if (status == QProcess::NormalExit && exitCode == 0) {
            emit message(enabled ? tr("%1 açılışta başlatılacak").arg(displayName)
                                 : tr("%1 açılışta başlatılmayacak").arg(displayName),
                         false);
        } else if (err.contains(QLatin1String("password is required"), Qt::CaseInsensitive)
                   || err.contains(QLatin1String("terminal is required"), Qt::CaseInsensitive)
                   || err.contains(QLatin1String("no tty present"), Qt::CaseInsensitive)) {
            emit message(enabled
                             ? tr("Açılışta başlatmayı değiştirmek için terminalde: sudo systemctl enable %1").arg(unit)
                             : tr("Açılışta başlatmayı değiştirmek için terminalde: sudo systemctl disable %1").arg(unit),
                         true);
        } else if (!err.isEmpty()) {
            emit message(err, true);
        } else {
            emit message(tr("İşlem başarısız"), true);
        }

        endUserCall();
    });

    proc->start();
}

void ServiceModel::setEnabled(int row, bool enabled)
{
    if (row < 0 || row >= m_units.size())
        return;

    const Unit u = m_units.at(row);
    if (!isManageableUnitName(u.unit)) {
        emit message(tr("Geçersiz birim adı: %1").arg(u.name), true);
        return;
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit message(tr("Sistem veri yoluna bağlanılamadı"), true);
        return;
    }

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.systemd1"),
        QStringLiteral("/org/freedesktop/systemd1"),
        QStringLiteral("org.freedesktop.systemd1.Manager"),
        enabled ? QStringLiteral("EnableUnitFiles") : QStringLiteral("DisableUnitFiles"));
    if (enabled)
        msg << QStringList{u.unit} << false << true;
    else
        msg << QStringList{u.unit} << false;

    const QString unit = u.unit;
    const QString unitName = u.name;
    m_userCalls++;
    if (m_userCalls == 1)
        setBusy(true);

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, unit, unitName, enabled](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError()) {
            const QDBusError error = reply.error();
            if (isAuthorisationError(error)) {
                startPrivilegedFallback(unit, unitName, enabled);
                return;
            }
            handleError(error);
            endUserCall();
            return;
        }

        QDBusMessage reloadMsg = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.systemd1"),
            QStringLiteral("/org/freedesktop/systemd1"),
            QStringLiteral("org.freedesktop.systemd1.Manager"),
            QStringLiteral("Reload"));
        auto *reloadWatcher = new QDBusPendingCallWatcher(
            QDBusConnection::systemBus().asyncCall(reloadMsg), this);
        connect(reloadWatcher, &QDBusPendingCallWatcher::finished, this,
                [this, unitName, enabled](QDBusPendingCallWatcher *reload) {
            reload->deleteLater();
            QDBusPendingReply<> rr = *reload;
            if (rr.isError())
                handleError(rr.error());
            else
                emit message(enabled ? tr("%1 açılışta başlatılacak").arg(unitName)
                                     : tr("%1 açılışta başlatılmayacak").arg(unitName),
                             false);

            endUserCall();
        });
    });
}

QString ServiceModel::journalCommand(int row) const
{
    if (row < 0 || row >= m_units.size())
        return QString();
    return QStringLiteral("journalctl -u %1 -f").arg(m_units.at(row).unit);
}

int ServiceModel::indexOfUnit(const QString &unit) const
{
    for (int i = 0; i < m_units.size(); ++i) {
        if (m_units.at(i).unit == unit)
            return i;
    }
    return -1;
}

QVariantMap ServiceModel::unitAt(int row) const
{
    QVariantMap map;
    if (row < 0 || row >= m_units.size())
        return map;

    const Unit &u = m_units.at(row);
    map.insert(QStringLiteral("name"), u.name);
    map.insert(QStringLiteral("description"), u.description);
    map.insert(QStringLiteral("state"), u.state);
    map.insert(QStringLiteral("stateKind"), u.stateKind);
    map.insert(QStringLiteral("enabled"), u.enabled);
    map.insert(QStringLiteral("unit"), u.unit);
    return map;
}

void ServiceModel::handleError(const QDBusError &error)
{
    if (isAuthorisationError(error)) {
        emit message(tr("Yetki gerekiyor: konsolos polkit kuralı kurulu değil (scripts/install.sh)"),
                     true);
        return;
    }

    const QString text = error.message();
    emit message(text.isEmpty() ? tr("İşlem başarısız") : text, true);
}

} // namespace konsolossysmon
