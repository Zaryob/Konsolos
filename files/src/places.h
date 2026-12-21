#pragma once

#include <QList>
#include <QString>
#include <QVariantMap>

namespace pt35files {

struct Place {
    QString name;
    QString path;

    QVariantMap toVariantMap() const;
};

QList<Place> buildPlaces(const QString &home = QString());

} // namespace pt35files
