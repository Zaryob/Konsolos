#include "notifierbus.h"

#include "notifier.h"

#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcNotifierBus, "konsolos.notifier")

NotifierBus::NotifierBus(QObject *parent)
    : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qCWarning(lcNotifierBus) << "no session bus; D-Bus notifications are off";
        return;
    }

    m_registered = bus.registerObject(QString::fromLatin1(kPath), this,
                                      QDBusConnection::ExportScriptableSlots)
                   && bus.registerService(QString::fromLatin1(kService));
    if (!m_registered)
        qCWarning(lcNotifierBus) << "could not register" << kService;

    bus.connect(QString(), QString::fromLatin1(kRetroPath), QString::fromLatin1(kRetroInterface),
                QStringLiteral("GameStateChanged"), this, SLOT(onGameStateChanged(bool)));

    m_watcher = new QDBusServiceWatcher(QString::fromLatin1(kRetroService), bus,
                                        QDBusServiceWatcher::WatchForUnregistration, this);
    connect(m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, &NotifierBus::onRetroGone);
}

void NotifierBus::Post(const QString &text, const QString &kind, const QString &category)
{
    // Messages from other processes are capped so one app cannot fill the screen.
    Notifier::instance()->post(text.left(200), kind, category);
}

void NotifierBus::onGameStateChanged(bool playing)
{
    Notifier::instance()->setGameMode(playing);
}

void NotifierBus::onRetroGone()
{
    Notifier::instance()->setGameMode(false);
}
