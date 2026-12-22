#include "package.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace apps {

QList<ZipEntry> parseZipInfo(const QString &output)
{
    // `unzip -Z -l`: mode, version, os, size, type, compressed, method, date,
    // time, name. "-rw-r--r--  3.0 unx  123 tx  100 defN 24-Dec-21 12:00 qml/Main.qml"
    static const QRegularExpression re(
        QStringLiteral(R"(^([-dlrwxsStT?]{10})\s+\S+\s+\S+\s+(\d+)\s+\S+\s+\S+\s+\S+\s+\S+\s+\S+\s(.+)$)"));
    QList<ZipEntry> out;
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        const auto m = re.match(line);
        if (!m.hasMatch())
            continue;
        ZipEntry e;
        const QString mode = m.captured(1);
        e.isLink = mode.startsWith(QLatin1Char('l'));
        e.isDir = mode.startsWith(QLatin1Char('d')) || m.captured(3).endsWith(QLatin1Char('/'));
        e.size = m.captured(2).toLongLong();
        e.path = m.captured(3);
        out.append(e);
    }
    return out;
}

QString checkEntries(const QList<ZipEntry> &entries)
{
    if (entries.isEmpty())
        return QStringLiteral("empty package");
    if (entries.size() > kMaxEntries)
        return QStringLiteral("too many files");
    qint64 total = 0;
    bool hasManifest = false;
    for (const ZipEntry &e : entries) {
        if (e.isLink)
            return QStringLiteral("links are not allowed: %1").arg(e.path);
        QString p = e.path;
        if (e.isDir && p.endsWith(QLatin1Char('/')))
            p.chop(1);
        if (!isSafeRelativePath(p))
            return QStringLiteral("unsafe path: %1").arg(e.path);
        total += e.size;
        if (total > kMaxUnpackedBytes)
            return QStringLiteral("package is larger than %1 MB").arg(kMaxUnpackedBytes / 1048576);
        if (p == QLatin1String("manifest.toml"))
            hasManifest = true;
    }
    if (!hasManifest)
        return QStringLiteral("manifest.toml is missing at the top of the package");
    return {};
}

QString logPath(const QString &id)
{
    const QByteArray base = qgetenv("KONSOLOS_APPS_DIR");
    if (!base.isEmpty())
        return QString::fromLocal8Bit(base) + QStringLiteral("/app-logs/%1.log").arg(id);
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation)
        + QStringLiteral("/konsolos/apps/%1.log").arg(id);
}

bool checkAppDir(const QString &dir, Manifest *out, QString *error)
{
    QFile f(dir + QStringLiteral("/manifest.toml"));
    if (!f.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("manifest.toml not found");
        return false;
    }
    if (f.size() > 64 * 1024) {
        *error = QStringLiteral("manifest.toml is too large");
        return false;
    }
    Manifest m;
    if (!parseManifest(f.readAll(), &m, error))
        return false;
    const QString canonical = QFileInfo(dir).canonicalFilePath();
    QDirIterator it(dir, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo fi(it.next());
        if (fi.isSymLink() && !fi.canonicalFilePath().startsWith(canonical + QLatin1Char('/'))) {
            *error = QStringLiteral("link leaves the app folder: %1").arg(fi.fileName());
            return false;
        }
    }
    if (!QFileInfo(dir + QLatin1Char('/') + m.entry).isFile()) {
        *error = QStringLiteral("entry %1 not found").arg(m.entry);
        return false;
    }
    if (!m.icon.isEmpty() && !QFileInfo(dir + QLatin1Char('/') + m.icon).isFile()) {
        *error = QStringLiteral("icon %1 not found").arg(m.icon);
        return false;
    }
    static const QRegularExpression guide(QStringLiteral("^agent(\\.[a-z]{2})?\\.md$"));
    for (const QFileInfo &fi : QDir(dir).entryInfoList(QDir::Files)) {
        if (guide.match(fi.fileName()).hasMatch() && fi.size() > kMaxGuideBytes) {
            *error = QStringLiteral("%1 is larger than %2 KB").arg(fi.fileName()).arg(kMaxGuideBytes / 1024);
            return false;
        }
    }
    *out = m;
    return true;
}

bool unpack(const QString &kpkPath, const QString &stagingRoot, Unpacked *out, QString *error)
{
    const QString unzip = QStandardPaths::findExecutable(QStringLiteral("unzip"));
    if (unzip.isEmpty()) {
        *error = QStringLiteral("unzip is not installed");
        return false;
    }
    // 1) Look before extracting anything.
    QProcess list;
    list.start(unzip, {QStringLiteral("-Z"), QStringLiteral("-l"), kpkPath});
    if (!list.waitForFinished(15000) || list.exitCode() != 0) {
        *error = QStringLiteral("not a valid package");
        return false;
    }
    const QString why = checkEntries(parseZipInfo(QString::fromUtf8(list.readAllStandardOutput())));
    if (!why.isEmpty()) {
        *error = why;
        return false;
    }

    // 2) Extract into a fresh directory; never over existing files.
    QDir().mkpath(stagingRoot);
    QTemporaryDir staging(stagingRoot + QStringLiteral("/kpk-XXXXXX"));
    if (!staging.isValid()) {
        *error = QStringLiteral("cannot create a staging folder");
        return false;
    }
    QProcess ex;
    ex.start(unzip, {QStringLiteral("-qq"), QStringLiteral("-n"), kpkPath, QStringLiteral("-d"), staging.path()});
    if (!ex.waitForFinished(60000) || ex.exitCode() != 0) {
        *error = QStringLiteral("could not unpack the package");
        return false;
    }

    // 3) Check what actually landed on disk.
    Manifest m;
    if (!checkAppDir(staging.path(), &m, error))
        return false;
    QDirIterator it(staging.path(), QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        if (QFileInfo(it.next()).isSymLink()) {
            *error = QStringLiteral("links are not allowed");
            return false;
        }
    }

    // 4) Signature: a .minisig next to the package, checked when minisign
    //    and a trusted key exist. Otherwise the app is a developer app.
    out->signedPackage = false;
    const QString sig = kpkPath + QStringLiteral(".minisig");
    const QString minisign = QStandardPaths::findExecutable(QStringLiteral("minisign"));
    const QString keys = QDir::homePath() + QStringLiteral("/.config/konsolos/trusted-keys");
    if (QFileInfo::exists(sig) && !minisign.isEmpty() && QFileInfo(keys).isDir()) {
        for (const QFileInfo &key : QDir(keys).entryInfoList({QStringLiteral("*.pub")}, QDir::Files)) {
            QProcess v;
            v.start(minisign, {QStringLiteral("-V"), QStringLiteral("-q"), QStringLiteral("-p"),
                               key.absoluteFilePath(), QStringLiteral("-m"), kpkPath});
            if (v.waitForFinished(15000) && v.exitCode() == 0) {
                out->signedPackage = true;
                out->signer = key.completeBaseName();
                break;
            }
        }
    }

    staging.setAutoRemove(false);
    out->dir = staging.path();
    out->manifest = m;
    return true;
}

} // namespace apps
