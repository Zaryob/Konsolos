#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "dirmodel.h"
#include "drives.h"
#include "fileops.h"
#include "netmounts.h"
#include "places.h"

namespace konsolosfiles::qml {

class DirModelItem : public konsolosfiles::DirModel
{
    Q_OBJECT
    QML_NAMED_ELEMENT(DirModel)

public:
    explicit DirModelItem(QObject *parent = nullptr)
        : konsolosfiles::DirModel(parent) {}

    Q_INVOKABLE QVariantMap entry(int row) const;
};

class FileOpsItem : public konsolosfiles::FileOps
{
    Q_OBJECT
    QML_NAMED_ELEMENT(FileOps)

public:
    explicit FileOpsItem(QObject *parent = nullptr)
        : konsolosfiles::FileOps(parent) {}
};

class DrivesItem : public konsolosfiles::Drives
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Drives)

public:
    explicit DrivesItem(QObject *parent = nullptr)
        : konsolosfiles::Drives(parent) {}
};

class NetMountsItem : public konsolosfiles::NetMounts
{
    Q_OBJECT
    QML_NAMED_ELEMENT(NetMounts)

public:
    explicit NetMountsItem(QObject *parent = nullptr)
        : konsolosfiles::NetMounts(parent) {}
};

class PlacesItem : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Places)
    Q_PROPERTY(QVariantList places READ places NOTIFY placesChanged)
    Q_PROPERTY(QString home READ home CONSTANT)

public:
    explicit PlacesItem(QObject *parent = nullptr);

    QVariantList places() const { return m_places; }
    QString home() const { return m_home; }

    Q_INVOKABLE void refresh();

signals:
    void placesChanged();

private:
    QVariantList m_places;
    QString m_home;
};

class FilePreview : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(FilePreview)

public:
    explicit FilePreview(QObject *parent = nullptr)
        : QObject(parent) {}

    Q_INVOKABLE QVariantMap preview(const QString &path) const;
};

class FileTools : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(FileTools)

public:
    explicit FileTools(QObject *parent = nullptr)
        : QObject(parent) {}

    Q_INVOKABLE bool onPath(const QString &name) const;
};

} // namespace konsolosfiles::qml
