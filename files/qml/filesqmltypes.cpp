#include "filesqmltypes.h"

#include <QDir>
#include <QStandardPaths>

#include "preview.h"

namespace konsolosfiles::qml {

namespace {

QVariant roleValue(const konsolosfiles::DirModel &model, int row, int role)
{
    return model.data(model.index(row, 0), role);
}

} // namespace

QVariantMap DirModelItem::entry(int row) const
{
    QVariantMap map;
    if (row < 0 || row >= rowCount())
        return map;

    map.insert(QStringLiteral("name"), roleValue(*this, row, NameRole).toString());
    map.insert(QStringLiteral("path"), roleValue(*this, row, PathRole).toString());
    map.insert(QStringLiteral("isDir"), roleValue(*this, row, IsDirRole).toBool());
    map.insert(QStringLiteral("size"), roleValue(*this, row, SizeRole).toLongLong());
    map.insert(QStringLiteral("sizeText"), roleValue(*this, row, SizeTextRole).toString());
    map.insert(QStringLiteral("modified"), roleValue(*this, row, ModifiedRole));
    map.insert(QStringLiteral("modifiedText"), roleValue(*this, row, ModifiedTextRole).toString());
    map.insert(QStringLiteral("gitStatus"), roleValue(*this, row, GitStatusRole).toString());
    map.insert(QStringLiteral("marked"), roleValue(*this, row, MarkedRole).toBool());
    map.insert(QStringLiteral("mime"), roleValue(*this, row, MimeRole).toString());
    map.insert(QStringLiteral("isLink"), roleValue(*this, row, IsLinkRole).toBool());
    map.insert(QStringLiteral("permissions"), roleValue(*this, row, PermissionsRole).toString());
    map.insert(QStringLiteral("owner"), roleValue(*this, row, OwnerRole).toString());
    return map;
}

PlacesItem::PlacesItem(QObject *parent)
    : QObject(parent)
    , m_home(QDir::homePath())
{
    refresh();
}

void PlacesItem::refresh()
{
    m_places.clear();
    const QList<konsolosfiles::Place> list = konsolosfiles::buildPlaces(m_home);
    for (const konsolosfiles::Place &place : list)
        m_places.append(place.toVariantMap());
    emit placesChanged();
}

QVariantMap FilePreview::preview(const QString &path) const
{
    const konsolosfiles::Preview result = konsolosfiles::Preview::forFile(path);

    QVariantMap map;
    map.insert(QStringLiteral("kind"), result.kind);
    map.insert(QStringLiteral("text"), result.text);
    map.insert(QStringLiteral("mimeComment"), result.mimeComment);
    map.insert(QStringLiteral("sizeText"), result.sizeText);
    return map;
}

bool FileTools::onPath(const QString &name) const
{
    return !QStandardPaths::findExecutable(name).isEmpty();
}

} // namespace konsolosfiles::qml
