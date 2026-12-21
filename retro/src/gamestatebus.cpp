#include "gamestatebus.h"

#ifdef KONSOLOS_HAVE_DBUS
#include <QDBusConnection>
#endif

GameStateBus::GameStateBus(QObject *parent)
    : QObject(parent)
{
#ifdef KONSOLOS_HAVE_DBUS
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    // Only one player is expected; a second one simply does not register.
    m_registered = bus.registerService(QStringLiteral("org.konsolos.Retro"))
                   && bus.registerObject(QStringLiteral("/Retro"), this,
                                         QDBusConnection::ExportScriptableSlots
                                             | QDBusConnection::ExportScriptableSignals);
#endif
}

GameStateBus::~GameStateBus()
{
    // Leave the shell in a sane state even if the game never ended cleanly.
    setPlaying(false);
}

void GameStateBus::setPlaying(bool playing)
{
    if (m_playing == playing)
        return;
    m_playing = playing;
    if (m_registered)
        emit GameStateChanged(playing);
}
