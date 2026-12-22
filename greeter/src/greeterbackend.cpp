#include "greeterbackend.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSaveFile>
#include <QVariantMap>

namespace {

// On a keyboard layout change the process exits with this code; the wrapper script restarts it.
constexpr int kSwitchLayoutExitCode = 10;

QString stateDir()
{
    const QString dir = qEnvironmentVariable("KONSOLOS_GREETER_STATE_DIR");
    return dir.isEmpty() ? QStringLiteral("/var/lib/konsolos-greeter") : dir;
}

// Layout names contain only lower-case letters, digits, '_' and '-' (the wrapper filters the same way).
QString sanitizeLayout(const QString &raw)
{
    QString out;
    const QString lower = raw.trimmed().toLower();
    for (const QChar c : lower) {
        if ((c >= QLatin1Char('a') && c <= QLatin1Char('z'))
            || (c >= QLatin1Char('0') && c <= QLatin1Char('9'))
            || c == QLatin1Char('_') || c == QLatin1Char('-'))
            out.append(c);
    }
    return out;
}

void appendUnique(QStringList &list, const QString &raw)
{
    const QString id = sanitizeLayout(raw);
    if (!id.isEmpty() && !list.contains(id))
        list.append(id);
}

// The XKBLAYOUT line in /etc/default/keyboard; may be a comma-separated list.
QStringList systemLayouts()
{
    QStringList out;
    QFile f(QStringLiteral("/etc/default/keyboard"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return out;
    while (!f.atEnd()) {
        QString line = QString::fromUtf8(f.readLine()).trimmed();
        if (line.startsWith(QLatin1String("export ")))
            line = line.mid(7).trimmed();
        if (!line.startsWith(QLatin1String("XKBLAYOUT")))
            continue;
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq < 0)
            continue;
        QString value = line.mid(eq + 1).trimmed();
        if (value.size() >= 2
            && (value.startsWith(QLatin1Char('"')) || value.startsWith(QLatin1Char('\'')))
            && value.endsWith(value.at(0)))
            value = value.mid(1, value.size() - 2);
        const QStringList parts = value.split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString &part : parts)
            appendUnique(out, part);
    }
    return out;
}

QString currentLayout()
{
    const QStringList parts =
        qEnvironmentVariable("XKB_DEFAULT_LAYOUT").split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString id = sanitizeLayout(part);
        if (!id.isEmpty())
            return id;
    }
    return QStringLiteral("us");
}

QStringList availableLayouts(const QString &current)
{
    QStringList out;
    const QString env = qEnvironmentVariable("KONSOLOS_GREETER_LAYOUTS");
    if (!env.trimmed().isEmpty()) {
        const QStringList parts = env.split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString &part : parts)
            appendUnique(out, part);
    } else {
        const QStringList system = systemLayouts();
        for (const QString &id : system)
            appendUnique(out, id);
        appendUnique(out, QStringLiteral("tr"));
        appendUnique(out, QStringLiteral("us"));
        appendUnique(out, QStringLiteral("gb"));
    }
    appendUnique(out, current);
    return out;
}

QString nextLayoutFor(const QStringList &layouts, const QString &current)
{
    if (layouts.isEmpty())
        return current;
    const int idx = layouts.indexOf(current);
    return layouts.at((idx + 1) % layouts.size());
}

} // namespace

GreeterBackend::GreeterBackend(QObject *parent)
    : QObject(parent)
{
    m_layout = currentLayout();
    m_layouts = availableLayouts(m_layout);
    loadUsers();
    QFile f(stateFile());
    if (f.open(QIODevice::ReadOnly | QIODevice::Text))
        m_lastUser = QString::fromUtf8(f.readLine()).trimmed();
    if (m_lastUser.isEmpty() && !m_users.isEmpty())
        m_lastUser = m_users.first().toMap().value(QStringLiteral("name")).toString();
}

QString GreeterBackend::stateFile() const
{
    // A place the greeter user can write to.
    // The tmpfiles entry or the installer creates /var/lib/konsolos-greeter.
    const QString override = qEnvironmentVariable("KONSOLOS_GREETER_STATE");
    if (!override.isEmpty())
        return override;
    return QDir(stateDir()).filePath(QStringLiteral("last-user"));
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
    const QString passwd = qEnvironmentVariable("KONSOLOS_PASSWD_FILE", QStringLiteral("/etc/passwd"));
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
    // logind lets the active local session shut down without asking polkit.
    QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("poweroff")});
}

void GreeterBackend::reboot()
{
    QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("reboot")});
}

void GreeterBackend::switchLayout()
{
    if (m_layouts.size() < 2)
        return;

    const QString next = nextLayoutFor(m_layouts, m_layout);
    QDir dir(stateDir());
    dir.mkpath(QStringLiteral("."));
    const QString path = dir.filePath(QStringLiteral("layout"));

    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(next.toUtf8() + '\n');
        if (!file.commit())
            qWarning("konsolos-greeter: could not write the keyboard layout: %s", qPrintable(path));
    } else {
        qWarning("konsolos-greeter: could not open %s", qPrintable(path));
    }

    // EGLFS reads the layout only at startup; the wrapper script restarts the process.
    QCoreApplication::exit(kSwitchLayoutExitCode);
}
