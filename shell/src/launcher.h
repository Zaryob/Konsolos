#pragma once

#include <QObject>
#include <QSet>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Loads the list of apps (apps.json) and starts apps connected to the shell's
// Wayland socket.
//
// Order in which apps.json is looked for:
//   $KONSOLOS_APPS, ~/.config/konsolos/apps.json, /etc/konsolos/apps.json, /usr/share/konsolos/apps.json,
//   and finally the default list embedded in the build.
class Launcher : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString socketName READ socketName WRITE setSocketName NOTIFY socketNameChanged)
    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    Q_PROPERTY(QString appsSource READ appsSource NOTIFY appsChanged)

public:
    explicit Launcher(QObject *parent = nullptr);
    ~Launcher() override;

    QString socketName() const { return m_socketName; }
    void setSocketName(const QString &name);
    QVariantList apps() const { return m_apps; }
    QString appsSource() const { return m_appsSource; }

    // Starts the command with "sh -c 'exec ...'"; the client sees the shell as WAYLAND_DISPLAY.
    // The returned process id (pid) is matched with WaylandClient.processId to find out
    // which tile opened a window. Returns -1 if it could not be started.
    Q_INVOKABLE qint64 launch(const QString &command, const QString &title = QString());
    // The same for a program that only knows X11, in an X server of its own.
    Q_INVOKABLE qint64 launchX11(const QString &command, const QString &title = QString());
    // The launched process that a client belongs to: many programs are started by a script and
    // open their window from a child. The pid itself if it is not one of ours.
    Q_INVOKABLE qint64 launchedFrom(qint64 pid) const;
    Q_INVOKABLE bool isRunning(qint64 pid) const { return m_running.contains(pid); }
    // Stops a launched program with all its processes, and lets it go on.
    Q_INVOKABLE void suspend(qint64 pid);
    Q_INVOKABLE void resume(qint64 pid);
    // Tells the services of the login session which display is ours. Without it the desktop
    // portal cannot start, and programs wait 25 seconds for each question they ask it.
    Q_INVOKABLE void publishDisplay();
    Q_INVOKABLE void reloadApps();
    Q_INVOKABLE void powerOff();
    Q_INVOKABLE void reboot();

signals:
    void socketNameChanged();
    void appsChanged();
    void launchFailed(const QString &title, const QString &reason);
    // Emitted when a process ends. crashed: a crash, or an exit code of 128 or above.
    void appExited(qint64 pid, int exitCode, bool crashed);

private:
    QString m_socketName;
    QVariantList m_apps;
    QString m_appsSource;
    QSet<qint64> m_running;
    QSet<qint64> m_suspended;
};
