#include "launcher.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>

#include <csignal>
#include <memory>
#include <unistd.h>

Launcher::Launcher(QObject *parent)
    : QObject(parent)
{
    reloadApps();
}

// Every program runs in a session of its own (setsid), so its processes are found also when
// their parent has ended.
static void signalAll(qint64 session, int signal)
{
    const QStringList entries = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        bool ok = false;
        const pid_t pid = pid_t(entry.toLongLong(&ok));
        if (ok && pid > 1 && ::getsid(pid) == pid_t(session))
            ::kill(pid, signal);
    }
}

// Logging out ends the programs. A stopped one has to go on first to see the signal.
Launcher::~Launcher()
{
    for (const qint64 pid : std::as_const(m_running)) {
        signalAll(pid, SIGTERM);
        signalAll(pid, SIGCONT);
    }
}

qint64 Launcher::launchedFrom(qint64 pid) const
{
    if (pid <= 0)
        return pid;
    const qint64 session = ::getsid(pid_t(pid));
    return m_running.contains(session) ? session : pid;
}

void Launcher::suspend(qint64 pid)
{
    if (!m_running.contains(pid) || m_suspended.contains(pid))
        return;
    m_suspended.insert(pid);
    signalAll(pid, SIGSTOP);
}

void Launcher::resume(qint64 pid)
{
    if (m_suspended.remove(pid))
        signalAll(pid, SIGCONT);
}

void Launcher::publishDisplay()
{
    QProcess::startDetached(QStringLiteral("dbus-update-activation-environment"),
                            {QStringLiteral("--systemd"), QStringLiteral("WAYLAND_DISPLAY=") + m_socketName,
                             QStringLiteral("XDG_SESSION_TYPE=wayland"), QStringLiteral("XDG_CURRENT_DESKTOP=konsolos")});
}

void Launcher::setSocketName(const QString &name)
{
    if (name == m_socketName)
        return;
    m_socketName = name;
    emit socketNameChanged();
}

void Launcher::reloadApps()
{
    QStringList candidates;
    const QString env = qEnvironmentVariable("KONSOLOS_APPS");
    if (!env.isEmpty())
        candidates << env;
    candidates << QDir::homePath() + QStringLiteral("/.config/konsolos/apps.json")
               << QStringLiteral("/etc/konsolos/apps.json")
               << QStringLiteral("/usr/share/konsolos/apps.json")
               << QStringLiteral(":/konsolos/apps.json");

    for (const QString &path : candidates) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isArray()) {
            qWarning("konsolos: could not read %s: %s", qPrintable(path), qPrintable(err.errorString()));
            continue;
        }
        m_apps = doc.array().toVariantList();
        m_appsSource = path;
        emit appsChanged();
        return;
    }
    m_apps.clear();
    m_appsSource.clear();
    emit appsChanged();
}

qint64 Launcher::launch(const QString &command, const QString &title)
{
    if (command.trimmed().isEmpty())
        return -1;

    auto *proc = new QProcess(this);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    // The shell's own EGLFS settings must not reach the clients.
    for (const QString &key : env.keys()) {
        if (key.startsWith(QLatin1String("QT_QPA_EGLFS")) || key == QLatin1String("QT_QPA_PLATFORM"))
            env.remove(key);
    }
    env.insert(QStringLiteral("WAYLAND_DISPLAY"), m_socketName);
    env.insert(QStringLiteral("XDG_SESSION_TYPE"), QStringLiteral("wayland"));
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("wayland"));
    env.insert(QStringLiteral("GDK_BACKEND"), QStringLiteral("wayland"));
    env.insert(QStringLiteral("SDL_VIDEODRIVER"), QStringLiteral("wayland"));
    env.insert(QStringLiteral("MOZ_ENABLE_WAYLAND"), QStringLiteral("1"));
    env.remove(QStringLiteral("DISPLAY"));
    proc->setProcessEnvironment(env);
    proc->setWorkingDirectory(QDir::homePath());
    proc->setProcessChannelMode(QProcess::ForwardedChannels);
    proc->setUnixProcessParameters(QProcess::UnixProcessFlag::CreateNewSession);

    const QString name = title.isEmpty() ? command : title;
    // The pid cannot be read after the process has ended; store it at the start.
    auto pid = std::make_shared<qint64>(0);
    connect(proc, &QProcess::errorOccurred, this, [this, proc, name](QProcess::ProcessError err) {
        // appExited reports crashes; only a failure to start is reported here.
        if (err == QProcess::FailedToStart) {
            emit launchFailed(name, proc->errorString());
            proc->deleteLater();
        }
    });
    connect(proc, &QProcess::finished, this,
            [this, proc, name, pid](int code, QProcess::ExitStatus status) {
        const bool crashed = status == QProcess::CrashExit || code >= 128;
        m_running.remove(*pid);
        m_suspended.remove(*pid);
        // 127: sh did not find the command (foot is not installed, for example)
        if (code == 127)
            //: Start error: the shell did not find the command
            emit launchFailed(name, tr("komut bulunamadı"));
        emit appExited(*pid, code, crashed);
        proc->deleteLater();
    });
    // "exec" turns the shell process into the app itself, so the pid stays the same.
    proc->start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), QStringLiteral("exec ") + command});
    *pid = proc->processId();
    if (!proc->waitForStarted(2000)) {
        proc->deleteLater();
        return -1;
    }
    m_running.insert(*pid);
    return *pid;
}

qint64 Launcher::launchX11(const QString &command, const QString &title)
{
    QString quoted = command;
    quoted.replace(QLatin1Char('\''), QLatin1String("'\\''"));
    return launch(QStringLiteral("konsolos-x11 '%1'").arg(quoted), title.isEmpty() ? command : title);
}

void Launcher::powerOff()
{
    QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("poweroff")});
}

void Launcher::reboot()
{
    QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("reboot")});
}
