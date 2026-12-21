#include "savepaths.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

namespace konsolos::savepaths {

namespace {

QString systemFolder(const QString &systemId)
{
    const QString id = systemId.trimmed().toLower();
    return id.isEmpty() ? QString() : safeName(id);
}

QString folder(const QString &dataDir, const QString &kind, const QString &systemId)
{
    QString dir = dataDir + QLatin1Char('/') + kind;
    const QString sub = systemFolder(systemId);
    if (!sub.isEmpty())
        dir += QLatin1Char('/') + sub;
    return dir;
}

QString metaCore(const QString &base)
{
    QFile file(base + QStringLiteral(".json"));
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    return doc.isObject() ? doc.object().value(QStringLiteral("core")).toString() : QString();
}

} // namespace

QString safeName(const QString &name)
{
    QString out = name;
    for (qsizetype i = 0; i < out.size(); ++i) {
        const QChar ch = out.at(i);
        if (ch == QLatin1Char('/') || ch == QLatin1Char('\\')
            || ch == QLatin1Char(':') || ch.category() == QChar::Other_Control)
            out[i] = QLatin1Char('_');
    }
    return out.isEmpty() ? QStringLiteral("oyun") : out;
}

QString slotName(int slot)
{
    return slot == 0 ? QStringLiteral("auto") : QStringLiteral("slot%1").arg(slot);
}

QString sramPath(const QString &dataDir, const QString &systemId, const QString &title)
{
    return folder(dataDir, QStringLiteral("saves"), systemId)
           + QLatin1Char('/') + safeName(title) + QStringLiteral(".srm");
}

QString stateDir(const QString &dataDir, const QString &systemId, const QString &title)
{
    return folder(dataDir, QStringLiteral("states"), systemId)
           + QLatin1Char('/') + safeName(title);
}

QString slotBase(const QString &dataDir, const QString &systemId, const QString &title, int slot)
{
    return stateDir(dataDir, systemId, title) + QLatin1Char('/') + slotName(slot);
}

QString legacySramPath(const QString &dataDir, const QString &title)
{
    return dataDir + QStringLiteral("/saves/") + safeName(title) + QStringLiteral(".srm");
}

QString legacyStateDir(const QString &dataDir, const QString &title)
{
    return dataDir + QStringLiteral("/states/") + safeName(title);
}

QString legacySlotBase(const QString &dataDir, const QString &title, int slot)
{
    return legacyStateDir(dataDir, title) + QLatin1Char('/') + slotName(slot);
}

QString readableSramPath(const QString &dataDir, const QString &systemId,
                         const QString &title, qint64 expectedSize)
{
    const QString path = sramPath(dataDir, systemId, title);
    if (QFileInfo::exists(path))
        return path;

    const QString old = legacySramPath(dataDir, title);
    if (old == path)
        return path;

    const QFileInfo oldInfo(old);
    if (expectedSize > 0 && oldInfo.isFile() && oldInfo.size() == expectedSize)
        return old;
    return path;
}

QString readableSlotBase(const QString &dataDir, const QString &systemId,
                         const QString &title, int slot, const QString &coreName)
{
    const QString base = slotBase(dataDir, systemId, title, slot);
    if (QFileInfo(base + QStringLiteral(".state")).isFile())
        return base;

    const QString old = legacySlotBase(dataDir, title, slot);
    if (old == base || !QFileInfo(old + QStringLiteral(".state")).isFile())
        return QString();
    return !coreName.isEmpty() && metaCore(old) == coreName ? old : QString();
}

} // namespace konsolos::savepaths
