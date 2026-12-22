#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace konsolosstore {

// The apps installed from the store, kept in ~/.config/konsolos/store.json so that the Apps
// screen can show them without reading the whole catalogue.
class StoreTiles : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // {package, name, summary, iconPath, command, terminal}
    Q_PROPERTY(QVariantList tiles READ tiles NOTIFY tilesChanged)

public:
    explicit StoreTiles(QObject *parent = nullptr);

    QVariantList tiles() const { return m_tiles; }

    Q_INVOKABLE void add(const QVariantMap &tile);
    Q_INVOKABLE void remove(const QString &package);

signals:
    void tilesChanged();

private:
    void save();

    QString m_path;
    QVariantList m_tiles;
};

} // namespace konsolosstore
