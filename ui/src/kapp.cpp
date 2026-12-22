#include "kapp.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlEngine>
#include <QSaveFile>

#ifdef KONSOLOS_HAVE_DBUS
#include <QDBusConnection>
#include <QDBusMessage>
#endif

namespace {

KApp::Config &config()
{
    static KApp::Config c;
    return c;
}

constexpr qint64 kMaxFile = 4 * 1024 * 1024;

bool safeRelative(const QString &path)
{
    if (path.isEmpty() || path.startsWith(QLatin1Char('/')) || path.contains(QLatin1Char('\\')))
        return false;
    for (const QString &part : path.split(QLatin1Char('/'))) {
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String(".."))
            return false;
    }
    return true;
}

} // namespace

void KApp::configure(const Config &c)
{
    config() = c;
    if (!c.dataDir.isEmpty())
        QDir().mkpath(c.dataDir);
}

KApp *KApp::instance()
{
    static KApp *a = new KApp;
    return a;
}

KApp *KApp::create(QQmlEngine *, QJSEngine *)
{
    KApp *a = instance();
    QQmlEngine::setObjectOwnership(a, QQmlEngine::CppOwnership);
    return a;
}

QString KApp::id() const { return config().id; }
QString KApp::name() const { return config().name; }
QString KApp::accent() const { return config().accent; }
bool KApp::canNotify() const { return config().notifications; }
QString KApp::filesScope() const
{
    return config().documentsDir.isEmpty() ? QStringLiteral("own") : QStringLiteral("documents");
}

void KApp::setError(const QString &e)
{
    if (m_lastError == e)
        return;
    m_lastError = e;
    emit lastErrorChanged();
}

QString KApp::resolve(const QString &name) const
{
    if (!safeRelative(name))
        return {};
    QString base = config().dataDir;
    QString rel = name;
    if (name.startsWith(QLatin1String("documents/"))) {
        if (config().documentsDir.isEmpty())
            return {};
        base = config().documentsDir;
        rel = name.mid(10);
    }
    if (base.isEmpty() || rel.isEmpty())
        return {};
    const QString path = QDir(base).absoluteFilePath(rel);
    // A link inside the folder must not point outside it: the nearest
    // existing ancestor (or the file itself) has to stay under the base.
    const QString canonBase = QFileInfo(base).canonicalFilePath();
    if (canonBase.isEmpty())
        return {};
    QString probe = path;
    while (!QFileInfo::exists(probe) && probe.size() > base.size())
        probe = QFileInfo(probe).absolutePath();
    const QString canon = QFileInfo(probe).canonicalFilePath();
    if (canon.isEmpty() || !(canon + QLatin1Char('/')).startsWith(canonBase + QLatin1Char('/')))
        return {};
    return path;
}

QString KApp::readText(const QString &name)
{
    const QString path = resolve(name);
    if (path.isEmpty()) {
        setError(QStringLiteral("not allowed: %1").arg(name));
        return {};
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > kMaxFile)
        return {};
    setError(QString());
    return QString::fromUtf8(f.readAll());
}

bool KApp::writeText(const QString &name, const QString &text)
{
    const QString path = resolve(name);
    if (path.isEmpty()) {
        setError(QStringLiteral("not allowed: %1").arg(name));
        return false;
    }
    const QByteArray data = text.toUtf8();
    if (data.size() > kMaxFile) {
        setError(QStringLiteral("file too large"));
        return false;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
        setError(QStringLiteral("could not write %1").arg(name));
        return false;
    }
    setError(QString());
    return true;
}

bool KApp::exists(const QString &name)
{
    const QString path = resolve(name);
    return !path.isEmpty() && QFileInfo::exists(path);
}

bool KApp::remove(const QString &name)
{
    const QString path = resolve(name);
    return !path.isEmpty() && QFileInfo(path).isFile() && QFile::remove(path);
}

bool KApp::notify(const QString &text, const QString &kind)
{
    if (!config().notifications) {
        setError(QStringLiteral("the manifest does not allow notifications"));
        return false;
    }
#ifdef KONSOLOS_HAVE_DBUS
    QDBusMessage m = QDBusMessage::createMethodCall(QStringLiteral("org.konsolos.Shell"),
                                                    QStringLiteral("/Notifications"),
                                                    QStringLiteral("org.konsolos.Notifications"),
                                                    QStringLiteral("Post"));
    // The app's name goes first so the user knows who is talking.
    m << (config().name + QStringLiteral(": ") + text.left(160)) << kind << QStringLiteral("general");
    return QDBusConnection::sessionBus().send(m);
#else
    Q_UNUSED(kind)
    return false;
#endif
}
