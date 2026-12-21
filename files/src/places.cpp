#include "places.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace konsolosfiles {
namespace {

QString placeTr(const char *text)
{
    return QCoreApplication::translate("Places", text);
}

QString joinPath(const QString &dir, const QString &name)
{
    if (dir.endsWith(QLatin1Char('/')))
        return dir + name;
    return dir + QLatin1Char('/') + name;
}

} // namespace

QVariantMap Place::toVariantMap() const
{
    QVariantMap map;
    map.insert(QStringLiteral("name"), name);
    map.insert(QStringLiteral("path"), path);
    return map;
}

QList<Place> buildPlaces(const QString &home)
{
    QList<Place> places;
    const QString root = home.isEmpty() ? QDir::homePath() : home;
    if (root.isEmpty())
        return places;

    const auto add = [&places](const QString &name, const QString &path) {
        if (path.isEmpty())
            return;
        if (!QFileInfo(path).isDir())
            return;
        for (const Place &existing : places) {
            if (existing.path == path)
                return;
        }
        places.append(Place{name, path});
    };

    add(placeTr("Ev"), root);
    add(placeTr("Belgeler"),
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    add(placeTr("İndirilenler"),
        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    add(placeTr("Resimler"),
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
    add(placeTr("Müzik"), QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
    add(placeTr("Videolar"),
        QStandardPaths::writableLocation(QStandardPaths::MoviesLocation));

    const QStringList projectDirs = {QStringLiteral("projeler"), QStringLiteral("Projeler"),
                                     QStringLiteral("src"), QStringLiteral("Development")};
    for (const QString &candidate : projectDirs) {
        const QString path = joinPath(root, candidate);
        if (QFileInfo(path).isDir()) {
            places.append(Place{candidate, path});
            break;
        }
    }

    return places;
}

} // namespace konsolosfiles
