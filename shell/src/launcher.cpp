#include "launcher.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>

Launcher::Launcher(QObject *parent)
    : QObject(parent)
{
    reloadApps();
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
    const QString env = qEnvironmentVariable("PT35_APPS");
    if (!env.isEmpty())
        candidates << env;
    candidates << QDir::homePath() + QStringLiteral("/.config/pt35/apps.json")
               << QStringLiteral("/etc/pt35/apps.json")
               << QStringLiteral("/usr/share/pt35/apps.json")
               << QStringLiteral(":/pt35/apps.json");

    for (const QString &path : candidates) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isArray()) {
            qWarning("pt35: %s okunamadı: %s", qPrintable(path), qPrintable(err.errorString()));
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
    // Kabuğun kendi EGLFS ayarları istemcilere geçmesin.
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

    const QString name = title.isEmpty() ? command : title;
    connect(proc, &QProcess::errorOccurred, this, [this, proc, name](QProcess::ProcessError) {
        emit launchFailed(name, proc->errorString());
    });
    connect(proc, &QProcess::finished, this, [this, proc, name](int code, QProcess::ExitStatus) {
        // 127: sh komutu bulamadı (ör. foot kurulu değil)
        if (code == 127)
            emit launchFailed(name, QStringLiteral("komut bulunamadı"));
        proc->deleteLater();
    });
    // "exec" ile kabuk süreci uygulamanın kendisine dönüşür, pid aynı kalır.
    proc->start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), QStringLiteral("exec ") + command});
    if (!proc->waitForStarted(2000))
        return -1;
    return proc->processId();
}

void Launcher::powerOff()
{
    QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("poweroff")});
}

void Launcher::reboot()
{
    QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("reboot")});
}
