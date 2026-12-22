#include "logindwatcher.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>

#include <unistd.h>

namespace {

constexpr char kService[] = "org.freedesktop.login1";
constexpr char kManagerPath[] = "/org/freedesktop/login1";
constexpr char kManagerInterface[] = "org.freedesktop.login1.Manager";
constexpr char kSessionInterface[] = "org.freedesktop.login1.Session";

QString sessionPathForCurrentProcess(const QDBusConnection &bus)
{
    QDBusInterface manager(QString::fromLatin1(kService), QString::fromLatin1(kManagerPath),
                           QString::fromLatin1(kManagerInterface), bus);
    if (!manager.isValid())
        return QString();

    QDBusReply<QDBusObjectPath> reply =
        manager.call(QStringLiteral("GetSessionByPID"), static_cast<quint32>(::getpid()));
    if (reply.isValid() && !reply.value().path().isEmpty())
        return reply.value().path();

    const QString id = qEnvironmentVariable("XDG_SESSION_ID");
    if (id.isEmpty())
        return QString();

    QDBusReply<QDBusObjectPath> fallback = manager.call(QStringLiteral("GetSession"), id);
    if (fallback.isValid() && !fallback.value().path().isEmpty())
        return fallback.value().path();

    return QString();
}

} // namespace

LogindWatcher::LogindWatcher(QObject *parent)
    : QObject(parent)
{
}

void LogindWatcher::start()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        qWarning("konsolos-shell: no system D-Bus connection; the logind lock is not available");
        return;
    }

    const QString path = sessionPathForCurrentProcess(bus);
    if (path.isEmpty()) {
        qWarning("konsolos-shell: no logind session found; not listening for lock signals");
        return;
    }

    const bool lockConnected =
        bus.connect(QString::fromLatin1(kService), path, QString::fromLatin1(kSessionInterface),
                    QStringLiteral("Lock"), this, SLOT(handleLock()));
    const bool unlockConnected =
        bus.connect(QString::fromLatin1(kService), path, QString::fromLatin1(kSessionInterface),
                    QStringLiteral("Unlock"), this, SLOT(handleUnlock()));
    if (!lockConnected || !unlockConnected) {
        qWarning("konsolos-shell: could not subscribe to logind signals: %s", qPrintable(path));
        return;
    }

    m_sessionPath = path;
}

void LogindWatcher::handleLock()
{
    emit lockRequested();
}

void LogindWatcher::handleUnlock()
{
    emit unlockRequested();
}
