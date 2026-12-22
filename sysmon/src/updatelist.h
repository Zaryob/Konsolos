#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

class QProcess;

namespace konsolossysmon {

// One line of "apt list --upgradable".
struct PackageUpdate
{
    QString name;
    QString oldVersion;
    QString newVersion;
};

QList<PackageUpdate> parseUpgradable(const QString &output);

// The packages that have a newer version waiting. Reading the list needs no root.
class UpdateList : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList packages READ packages NOTIFY packagesChanged)

public:
    explicit UpdateList(QObject *parent = nullptr);
    ~UpdateList() override;

    QVariantList packages() const { return m_packages; }

    Q_INVOKABLE void refresh();

signals:
    void packagesChanged();

private:
    QVariantList m_packages;
    QProcess *m_list = nullptr;
};

} // namespace konsolossysmon
