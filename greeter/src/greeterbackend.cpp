#include "greeterbackend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QVariantMap>

GreeterBackend::GreeterBackend(QObject *parent)
    : QObject(parent)
{
    loadUsers();
    QFile f(stateFile());
    if (f.open(QIODevice::ReadOnly | QIODevice::Text))
        m_lastUser = QString::fromUtf8(f.readLine()).trimmed();
    if (m_lastUser.isEmpty() && !m_users.isEmpty())
        m_lastUser = m_users.first().toMap().value(QStringLiteral("name")).toString();
}

QString GreeterBackend::stateFile() const
{
    // greetd'nin greeter kullanıcısı için yazılabilir bir yer.
    // Paketteki tmpfiles/kurulum betiği /var/lib/pt35-greeter'ı oluşturur.
    const QString override = qEnvironmentVariable("PT35_GREETER_STATE");
    if (!override.isEmpty())
        return override;
    return QStringLiteral("/var/lib/pt35-greeter/last-user");
}

void GreeterBackend::setLastUser(const QString &name)
{
    if (name == m_lastUser)
        return;
    m_lastUser = name;
    QFile f(stateFile());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        f.write(name.toUtf8() + '\n');
    emit lastUserChanged();
}

void GreeterBackend::loadUsers()
{
    const QString passwd = qEnvironmentVariable("PT35_PASSWD_FILE", QStringLiteral("/etc/passwd"));
    QFile f(passwd);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        const QStringList p = line.split(QLatin1Char(':'));
        if (p.size() < 7)
            continue;
        bool ok = false;
        const int uid = p[2].toInt(&ok);
        if (!ok || uid < 1000 || uid >= 60000)
            continue;
        const QString shell = p[6];
        if (shell.endsWith(QLatin1String("nologin")) || shell.endsWith(QLatin1String("false")))
            continue;
        QString full = p[4].section(QLatin1Char(','), 0, 0).trimmed();
        if (full.isEmpty())
            full = p[0];
        QString initials;
        for (const QString &w : full.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
            initials += w.at(0).toUpper();
            if (initials.size() == 2)
                break;
        }
        QVariantMap u;
        u[QStringLiteral("name")] = p[0];
        u[QStringLiteral("fullName")] = full;
        u[QStringLiteral("initials")] = initials;
        m_users.append(u);
    }
}

void GreeterBackend::powerOff()
{
    // logind, etkin yerel oturuma polkit sormadan kapatma izni verir.
    QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("poweroff")});
}

void GreeterBackend::reboot()
{
    QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("reboot")});
}
