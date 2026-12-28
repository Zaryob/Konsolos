#include "smbshares.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>

namespace konsolosfiles {

namespace {

QString text(const char *key)
{
    return QCoreApplication::translate("NetMounts", key);
}

} // namespace

SmbShare parseSmbAddress(const QString &text)
{
    static const QRegularExpression hostName(QStringLiteral("^[A-Za-z0-9]([A-Za-z0-9._-]*[A-Za-z0-9])?$"));
    QString rest = text.trimmed();
    if (rest.startsWith(QLatin1String("smb:"), Qt::CaseInsensitive))
        rest = QUrl::fromPercentEncoding(rest.mid(4).toUtf8());
    rest.replace(QLatin1Char('\\'), QLatin1Char('/'));
    const QStringList parts = rest.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    SmbShare share;
    if (parts.isEmpty() || parts.contains(QStringLiteral("..")) || !hostName.match(parts.first()).hasMatch())
        return share;
    share.host = parts.first();
    share.path = parts.mid(1).join(QLatin1Char('/'));
    return share;
}

void setSmbUser(SmbShare *share, const QString &text)
{
    const QString name = text.trimmed();
    const qsizetype slash = name.indexOf(QLatin1Char('\\'));
    share->domain = slash > 0 ? name.left(slash) : QString();
    share->user = name.mid(slash + 1);
}

QString smbName(const SmbShare &share, const QStringList &taken)
{
    static const QRegularExpression other(QStringLiteral("[^A-Za-z0-9._-]+"));
    // Folder names keep to what NetMounts allows; Turkish letters lose their marks.
    QString name = share.host + (share.path.isEmpty() ? QString() : QLatin1Char('-') + share.path);
    name.replace(QChar(0x0131), QLatin1Char('i'));
    name = name.normalized(QString::NormalizationForm_D);
    name.remove(QRegularExpression(QStringLiteral("\\p{Mn}")));
    name.replace(other, QStringLiteral("-"));
    name = name.left(40);
    while (name.endsWith(QLatin1Char('-')))
        name.chop(1);
    QString free = name;
    for (int i = 2; taken.contains(free, Qt::CaseInsensitive); ++i)
        free = name + QLatin1Char('-') + QString::number(i);
    return free;
}

QList<SmbShare> loadSmbShares(const QString &file)
{
    QList<SmbShare> shares;
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly))
        return shares;
    for (const QJsonValue &value : QJsonDocument::fromJson(in.readAll()).array()) {
        const QJsonObject o = value.toObject();
        const auto get = [&o](const char *key) { return o.value(QLatin1String(key)).toString(); };
        const SmbShare share{get("name"), get("host"), get("path"), get("user"), get("domain"), get("secret")};
        if (!share.name.isEmpty() && !parseSmbAddress(share.host).host.isEmpty())
            shares.append(share);
    }
    return shares;
}

bool saveSmbShares(const QString &file, const QList<SmbShare> &shares)
{
    QJsonArray list;
    for (const SmbShare &share : shares)
        list.append(QJsonObject{{QStringLiteral("name"), share.name}, {QStringLiteral("host"), share.host},
                                {QStringLiteral("path"), share.path}, {QStringLiteral("user"), share.user},
                                {QStringLiteral("domain"), share.domain}, {QStringLiteral("secret"), share.secret}});
    QDir().mkpath(QFileInfo(file).path());
    QSaveFile out(file);
    return out.open(QIODevice::WriteOnly)
        && out.setPermissions(QFile::ReadOwner | QFile::WriteOwner)   // before anything is in it
        && out.write(QJsonDocument(list).toJson()) >= 0 && out.commit();
}

QProcessEnvironment smbEnvironment(const SmbShare &share, const QString &address)
{
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    // The user's own rclone settings, if there are any, have nothing to do with this.
    environment.insert(QStringLiteral("RCLONE_CONFIG"), QStringLiteral("/dev/null"));
    const auto set = [&environment](const char *key, const QString &value) {
        environment.insert(QStringLiteral("RCLONE_CONFIG_SHARE_") + QLatin1String(key), value);
    };
    set("TYPE", QStringLiteral("smb"));
    set("HOST", address);
    set("USER", share.user.isEmpty() ? QStringLiteral("guest") : share.user);
    if (!share.secret.isEmpty())
        set("PASS", share.secret);
    if (!share.domain.isEmpty())
        set("DOMAIN", share.domain);
    // What Windows does not allow in a name is replaced, but a full stop at the end is left as
    // it is: rclone 1.60 also replaces the "." of the folder it is in, and leaves a folder of
    // that name in every share it writes to.
    set("ENCODING", QStringLiteral("Slash,LtGt,DoubleQuote,Colon,Question,Asterisk,Pipe,BackSlash,Ctl,"
                                   "RightSpace,InvalidUtf8"));
    return environment;
}

QString smbErrorText(const QString &output)
{
    const QString lower = output.toLower();
    if (lower.contains(QLatin1String("logon is invalid")) || lower.contains(QLatin1String("authentication")))
        return text(QT_TRANSLATE_NOOP("NetMounts", "Kullanıcı adı ya da parola yanlış"));
    if (lower.contains(QLatin1String("permission denied")) || lower.contains(QLatin1String("access is denied"))
        || lower.contains(QLatin1String("access denied")))
        return text(QT_TRANSLATE_NOOP("NetMounts", "Bu kullanıcının buraya izni yok"));
    if (lower.contains(QLatin1String("share name cannot be found")) || lower.contains(QLatin1String("network name")))
        return text(QT_TRANSLATE_NOOP("NetMounts", "Bu bilgisayarda o adda bir paylaşım yok"));
    if (lower.contains(QLatin1String("timeout")) || lower.contains(QLatin1String("refused"))
        || lower.contains(QLatin1String("no route")) || lower.contains(QLatin1String("unreachable"))
        || lower.contains(QLatin1String("no such host")) || lower.contains(QLatin1String("reset by peer")))
        return text(QT_TRANSLATE_NOOP("NetMounts", "Bilgisayara ulaşılamıyor"));
    const QString line = output.trimmed().section(QLatin1Char('\n'), -1).section(QStringLiteral(": "), -1).trimmed();
    return line.isEmpty() ? text(QT_TRANSLATE_NOOP("NetMounts", "Bağlanamadı")) : line;
}

} // namespace konsolosfiles
