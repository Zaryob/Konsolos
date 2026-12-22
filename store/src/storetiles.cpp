#include "storetiles.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace konsolosstore {

StoreTiles::StoreTiles(QObject *parent)
    : QObject(parent)
    , m_path(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
             + QStringLiteral("/konsolos/store.json"))
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonArray apps = QJsonDocument::fromJson(file.readAll()).object()
                                .value(QLatin1String("apps")).toArray();
    for (const QJsonValue &value : apps) {
        const QVariantMap tile = value.toObject().toVariantMap();
        if (!tile.value(QStringLiteral("package")).toString().isEmpty()
            && !tile.value(QStringLiteral("command")).toString().isEmpty())
            m_tiles.append(tile);
    }
}

void StoreTiles::add(const QVariantMap &tile)
{
    const QString package = tile.value(QStringLiteral("package")).toString();
    m_tiles.removeIf([&package](const QVariant &old) {
        return old.toMap().value(QStringLiteral("package")).toString() == package;
    });
    m_tiles.append(tile);
    save();
    emit tilesChanged();
}

void StoreTiles::remove(const QString &package)
{
    const auto removed = m_tiles.removeIf([&package](const QVariant &old) {
        return old.toMap().value(QStringLiteral("package")).toString() == package;
    });
    if (removed == 0)
        return;
    save();
    emit tilesChanged();
}

void StoreTiles::save()
{
    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path);
    const QJsonObject root{{QStringLiteral("apps"), QJsonArray::fromVariantList(m_tiles)}};
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(root).toJson()) < 0 || !file.commit())
        qWarning("store: cannot write %s", qPrintable(m_path));
}

} // namespace konsolosstore
