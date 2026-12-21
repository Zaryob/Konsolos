// Tells the shell over the session bus whether a game is running.
//
// Service org.konsolos.Retro, object /Retro, interface org.konsolos.Retro:
// signal GameStateChanged(bool playing) and property-like method IsPlaying().
// The shell holds back ordinary notifications while a game runs, and the
// assistant service is stopped so it does not compete for the CPU.
#pragma once

#include <QObject>

class GameStateBus : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.konsolos.Retro")

public:
    explicit GameStateBus(QObject *parent = nullptr);
    ~GameStateBus() override;

    void setPlaying(bool playing);

public slots:
    Q_SCRIPTABLE bool IsPlaying() const { return m_playing; }

signals:
    Q_SCRIPTABLE void GameStateChanged(bool playing);

private:
    bool m_playing = false;
    bool m_registered = false;
};
