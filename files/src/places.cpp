#include "places.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace konsolosfiles {
namespace {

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

    add(QCoreApplication::translate("Places", "Ev"), root);
    add(QCoreApplication::translate("Places", "Belgeler"),
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    add(QCoreApplication::translate("Places", "İndirilenler"),
        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    add(QCoreApplication::translate("Places", "Resimler"),
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
    add(QCoreApplication::translate("Places", "Müzik"), QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
    add(QCoreApplication::translate("Places", "Videolar"),
        QStandardPaths::writableLocation(QStandardPaths::MoviesLocation));

    // Pictures taken in the game menu; the folder itself is a hidden one.
    add(QCoreApplication::translate("Places", "Oyun resimleri"),
        joinPath(root, QStringLiteral(".local/share/konsolos/retro/screenshots")));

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
