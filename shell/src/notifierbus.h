// D-Bus side of the notification queue, on the session bus.
//
// Service org.konsolos.Shell, object /Notifications, interface
// org.konsolos.Notifications: Post(text, kind, category) adds a notification.
// Out-of-process apps (the retro player, the assistant) use it.
//
// It also follows the retro player's org.konsolos.Retro service: the
// GameStateChanged(bool playing) signal turns the queue's game mode on and
// off, and the service going away (the player quit or crashed) turns it off.
#pragma once

#include <QObject>
#include <QString>

class QDBusServiceWatcher;

class NotifierBus : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.konsolos.Notifications")

public:
    static constexpr const char *kService = "org.konsolos.Shell";
    static constexpr const char *kPath = "/Notifications";
    static constexpr const char *kRetroService = "org.konsolos.Retro";
    static constexpr const char *kRetroPath = "/Retro";
    static constexpr const char *kRetroInterface = "org.konsolos.Retro";

    explicit NotifierBus(QObject *parent = nullptr);

    // false when there is no session bus or the name is taken.
    bool registered() const { return m_registered; }

public slots:
    Q_SCRIPTABLE void Post(const QString &text, const QString &kind, const QString &category);

private slots:
    void onGameStateChanged(bool playing);
    void onRetroGone();

private:
    bool m_registered = false;
    QDBusServiceWatcher *m_watcher = nullptr;
};
