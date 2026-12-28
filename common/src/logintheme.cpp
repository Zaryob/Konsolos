#include "logintheme.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

#include <fcntl.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

constexpr qint64 kMaxSize = 256 * 1024;

QString folder()
{
    return qEnvironmentVariable("KONSOLOS_LOGIN_THEMES", QStringLiteral("/var/lib/konsolos-themes"));
}

} // namespace

namespace logintheme {

bool write(const QJsonObject &theme, QString *error)
{
    const struct passwd *pw = ::getpwuid(::getuid());
    if (!pw || !pw->pw_name || !QFileInfo(folder()).isDir())
        return false;   // not installed on this machine: nothing to tell anybody

    const QByteArray json = QJsonDocument(theme).toJson(QJsonDocument::Compact);
    const QString path = QDir(folder()).filePath(QString::fromLocal8Bit(pw->pw_name));
    QFile old(path);
    if (old.open(QIODevice::ReadOnly) && old.read(kMaxSize) == json)
        return true;
    old.close();

    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(json) == json.size()
        && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther)
        && file.commit())
        return true;
    if (error)
        *error = file.errorString();
    return false;
}

QJsonObject read(const QString &user)
{
    if (user.isEmpty() || user.startsWith(QLatin1Char('.')) || user.contains(QLatin1Char('/')))
        return {};
    const struct passwd *pw = ::getpwnam(user.toLocal8Bit().constData());
    if (!pw)
        return {};
    const uid_t owner = pw->pw_uid;

    const QByteArray path = QDir(folder()).filePath(user).toLocal8Bit();
    const int fd = ::open(path.constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return {};
    QFile file;
    struct stat info {};
    if (::fstat(fd, &info) != 0 || !S_ISREG(info.st_mode) || info.st_uid != owner
        || info.st_size > kMaxSize || !file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return {};
    }
    return QJsonDocument::fromJson(file.read(kMaxSize)).object();
}

} // namespace logintheme
