#include "powercontrol.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

namespace konsolossysmon {

namespace {

constexpr char kService[] = "org.freedesktop.login1";
constexpr char kPath[] = "/org/freedesktop/login1";
constexpr char kInterface[] = "org.freedesktop.login1.Manager";

QString pcTr(const char *text)
{
    return QCoreApplication::translate("PowerControl", text);
}

} // namespace

PowerControl::PowerControl(QObject *parent)
    : QObject(parent)
{
    refresh();
}

void PowerControl::refresh()
{
    queryCapability(QStringLiteral("CanPowerOff"), &PowerControl::m_canPowerOff);
    queryCapability(QStringLiteral("CanReboot"), &PowerControl::m_canReboot);
}

void PowerControl::queryCapability(const QString &method, bool PowerControl::*member)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QString::fromLatin1(kService), QString::fromLatin1(kPath),
        QString::fromLatin1(kInterface), method);
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, member](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<QString> reply = *inner;
        const bool value = !reply.isError()
            && reply.value().compare(QLatin1String("yes"), Qt::CaseInsensitive) == 0;
        if (this->*member != value) {
            this->*member = value;
            emit capabilitiesChanged();
        }
    });
}

void PowerControl::powerOff()
{
    callAction(QStringLiteral("PowerOff"));
}

void PowerControl::reboot()
{
    callAction(QStringLiteral("Reboot"));
}

void PowerControl::callAction(const QString &method)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        emit message(pcTr("Sistem veri yoluna bağlanılamadı"), true);
        return;
    }

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QString::fromLatin1(kService), QString::fromLatin1(kPath),
        QString::fromLatin1(kInterface), method);
    msg << false;

    const QString methodName = method;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, methodName](QDBusPendingCallWatcher *inner) {
        inner->deleteLater();
        QDBusPendingReply<> reply = *inner;
        if (reply.isError()) {
            handleError(reply.error());
            return;
        }
        emit message(methodName == QLatin1String("Reboot")
                         ? tr("Yeniden başlatma istendi")
                         : tr("Kapatma istendi"),
                     false);
    });
}

void PowerControl::handleError(const QDBusError &error)
{
    const QString name = error.name();
    if (name == QLatin1String("org.freedesktop.DBus.Error.AccessDenied")
        || name == QLatin1String("org.freedesktop.DBus.Error.InteractiveAuthorizationRequired")
        || name.contains(QLatin1String("polkit"), Qt::CaseInsensitive)) {
        emit message(tr("Güç işlemi için yetki gerekiyor"), true);
        return;
    }

    const QString text = error.message();
    emit message(text.isEmpty() ? tr("Güç işlemi başarısız") : text, true);
}

} // namespace konsolossysmon
