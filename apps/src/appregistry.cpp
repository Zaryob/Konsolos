#include "appregistry.h"

#include "package.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

namespace {

QString baseDir()
{
    const QByteArray env = qgetenv("KONSOLOS_APPS_DIR");
    if (!env.isEmpty())
        return QString::fromLocal8Bit(env);
    return QDir::homePath() + QStringLiteral("/.local/share/konsolos");
}

qint64 folderSize(const QString &dir)
{
    qint64 total = 0;
    QDirIterator it(dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        total += it.fileInfo().size();
    }
    return total;
}

} // namespace

AppRegistry::AppRegistry(QObject *parent)
    : QObject(parent)
{
    refresh();
}

AppRegistry::~AppRegistry()
{
    dropStaging();
}

QString AppRegistry::appsRoot() { return baseDir() + QStringLiteral("/apps"); }
QString AppRegistry::dataRoot() { return baseDir() + QStringLiteral("/app-data"); }
QString AppRegistry::stagingRoot() { return baseDir() + QStringLiteral("/app-staging"); }

QStringList AppRegistry::packageFolders()
{
    const QString home = QDir::homePath();
    return {home + QStringLiteral("/Downloads"), home + QStringLiteral("/indirilen"), home};
}

void AppRegistry::setError(const QString &e)
{
    if (m_lastError == e)
        return;
    m_lastError = e;
    emit lastErrorChanged();
}

void AppRegistry::refresh()
{
    QVariantList list;
    const QDir root(appsRoot());
    for (const QFileInfo &fi : root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        apps::Manifest m;
        QString err;
        QVariantMap entry;
        if (!apps::checkAppDir(fi.absoluteFilePath(), &m, &err) || m.id != fi.fileName()) {
            // Shown so a broken app can still be removed.
            entry.insert(QStringLiteral("id"), fi.fileName());
            entry.insert(QStringLiteral("name"), fi.fileName());
            entry.insert(QStringLiteral("broken"), err.isEmpty() ? QStringLiteral("id mismatch") : err);
        } else {
            entry = apps::toVariant(m);
            entry.insert(QStringLiteral("broken"), QString());
        }
        entry.insert(QStringLiteral("dir"), fi.absoluteFilePath());
        entry.insert(QStringLiteral("data"), dataRoot() + QLatin1Char('/') + fi.fileName());
        entry.insert(QStringLiteral("log"), apps::logPath(fi.fileName()));
        const bool developer = !QFileInfo::exists(fi.absoluteFilePath() + QStringLiteral("/.signed"));
        entry.insert(QStringLiteral("developer"), developer);
        entry.insert(QStringLiteral("iconPath"), entry.value(QStringLiteral("icon")).toString().isEmpty()
                                                     ? QString()
                                                     : fi.absoluteFilePath() + QLatin1Char('/')
                                                           + entry.value(QStringLiteral("icon")).toString());
        list.append(entry);
    }
    if (list == m_apps)
        return;
    m_apps = list;
    emit appsChanged();
}

void AppRegistry::refreshPackages()
{
    QVariantList list;
    for (const QString &folder : packageFolders()) {
        const QDir d(folder);
        for (const QFileInfo &fi : d.entryInfoList({QStringLiteral("*.kpk")}, QDir::Files, QDir::Time)) {
            list.append(QVariantMap{{QStringLiteral("path"), fi.absoluteFilePath()},
                                    {QStringLiteral("name"), fi.fileName()},
                                    {QStringLiteral("size"), fi.size()},
                                    {QStringLiteral("folder"), folder}});
        }
    }
    m_packages = list;
    emit packagesChanged();
}

void AppRegistry::dropStaging()
{
    if (!m_stagingDir.isEmpty()) {
        QDir(m_stagingDir).removeRecursively();
        m_stagingDir.clear();
    }
}

bool AppRegistry::inspect(const QString &kpkPath)
{
    cancel();
    apps::Unpacked u;
    QString err;
    if (!apps::unpack(kpkPath, stagingRoot(), &u, &err)) {
        setError(err);
        return false;
    }
    m_stagingDir = u.dir;
    QVariantMap p = apps::toVariant(u.manifest);
    p.insert(QStringLiteral("package"), QFileInfo(kpkPath).fileName());
    p.insert(QStringLiteral("folder"), QFileInfo(kpkPath).absolutePath());
    p.insert(QStringLiteral("size"), QFileInfo(kpkPath).size());
    p.insert(QStringLiteral("unpackedSize"), folderSize(u.dir));
    p.insert(QStringLiteral("signed"), u.signedPackage);
    p.insert(QStringLiteral("signer"), u.signer);
    p.insert(QStringLiteral("iconPath"), u.manifest.icon.isEmpty() ? QString() : u.dir + QLatin1Char('/') + u.manifest.icon);
    // An update keeps the user's data; the screen says so.
    p.insert(QStringLiteral("update"), QFileInfo::exists(appsRoot() + QLatin1Char('/') + u.manifest.id));
    m_pending = p;
    setError(QString());
    emit pendingChanged();
    return true;
}

bool AppRegistry::confirm()
{
    if (m_stagingDir.isEmpty() || m_pending.isEmpty())
        return false;
    const QString id = m_pending.value(QStringLiteral("id")).toString();
    const QString target = appsRoot() + QLatin1Char('/') + id;
    QDir().mkpath(appsRoot());
    // Swap in place: old version aside, new one in, old one removed.
    const QString old = target + QStringLiteral(".old");
    QDir(old).removeRecursively();
    if (QFileInfo::exists(target) && !QDir().rename(target, old)) {
        setError(QStringLiteral("could not replace the old version"));
        return false;
    }
    if (!QDir().rename(m_stagingDir, target)) {
        if (QFileInfo::exists(old))
            QDir().rename(old, target);
        setError(QStringLiteral("could not install"));
        return false;
    }
    QDir(old).removeRecursively();
    if (m_pending.value(QStringLiteral("signed")).toBool()) {
        QFile mark(target + QStringLiteral("/.signed"));
        if (mark.open(QIODevice::WriteOnly))
            mark.write(m_pending.value(QStringLiteral("signer")).toString().toUtf8());
    }
    QDir().mkpath(dataRoot() + QLatin1Char('/') + id);
    m_stagingDir.clear();
    m_pending.clear();
    emit pendingChanged();
    refresh();
    emit installed(id);
    return true;
}

void AppRegistry::cancel()
{
    dropStaging();
    if (!m_pending.isEmpty()) {
        m_pending.clear();
        emit pendingChanged();
    }
}

bool AppRegistry::remove(const QString &id)
{
    if (!apps::isValidId(id) && !QFileInfo::exists(appsRoot() + QLatin1Char('/') + id)) {
        setError(QStringLiteral("unknown app"));
        return false;
    }
    if (id.contains(QLatin1Char('/')) || id.startsWith(QLatin1Char('.'))) {
        setError(QStringLiteral("unknown app"));
        return false;
    }
    const bool ok = QDir(appsRoot() + QLatin1Char('/') + id).removeRecursively();
    QDir(dataRoot() + QLatin1Char('/') + id).removeRecursively();
    QFile::remove(apps::logPath(id));
    refresh();
    return ok;
}

QString AppRegistry::commandFor(const QString &id) const
{
    return QStringLiteral("konsolos-app-runner %1").arg(appsRoot() + QLatin1Char('/') + id);
}
