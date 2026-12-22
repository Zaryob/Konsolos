#pragma once

#include <QAbstractListModel>
#include <QFutureWatcher>
#include <QSet>
#include <QString>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>

#include "storedata.h"

namespace konsolosstore {

// The apps and packages of the store, as a list that shows one category, the installed
// apps, or the results of a search. Reading them needs no root.
class StoreCatalog : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadingChanged)
    // false: the app catalogue of Debian has not been downloaded, only the picks are there.
    Q_PROPERTY(bool complete READ complete NOTIFY loadingChanged)
    // "picks", a category, "installed" or "search"
    Q_PROPERTY(QString view READ view WRITE setView NOTIFY viewChanged)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY viewChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // What is known about the package opened with openDetails().
    Q_PROPERTY(QVariantMap details READ details NOTIFY detailsChanged)

public:
    enum Role {
        PackageRole = Qt::UserRole + 1,
        NameRole,
        SummaryRole,
        CategoryRole,
        IconPathRole,
        GraphicalRole,
        InstalledRole
    };

    explicit StoreCatalog(QObject *parent = nullptr);
    ~StoreCatalog() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool loading() const { return m_loading; }
    bool loaded() const { return m_loaded; }
    bool complete() const { return m_complete; }
    int count() const { return int(m_rows.size()); }
    QString view() const { return m_view; }
    void setView(const QString &view);
    QString query() const { return m_query; }
    void setQuery(const QString &query);
    QVariantMap details() const { return m_details; }

    Q_INVOKABLE void load();                       // does nothing if it is loaded
    Q_INVOKABLE void reload();                     // after the package lists changed
    Q_INVOKABLE void refreshInstalled();
    Q_INVOKABLE void openDetails(const QString &package);
    Q_INVOKABLE void closeDetails();
    // How to start an installed package: {command, terminal}; empty if there is no way.
    Q_INVOKABLE QVariantMap launchInfo(const QString &package) const;

    Q_INVOKABLE QVariantMap about(const QString &package) const;    // {name, summary, iconPath}

signals:
    void loadingChanged();
    void viewChanged();
    void countChanged();
    void detailsChanged();

private:
    struct Loaded
    {
        QList<StoreItem> items;    // apps first, then the remaining packages
        QSet<QString> installed;
        bool complete = false;
    };

    static Loaded readEverything(const QString &locale);
    void startLoading();
    void rebuild();
    int indexOf(const QString &package) const;
    void addDetails(const QString &package, const QVariantMap &more);
    void runTool(const QString &program, const QStringList &arguments,
                 std::function<void(const QString &)> done);

    QList<StoreItem> m_items;
    QHash<QString, int> m_byPackage;
    QSet<QString> m_installed;
    QList<int> m_rows;
    QString m_view = QStringLiteral("picks");
    QString m_query;
    QVariantMap m_details;
    bool m_loading = false;
    bool m_loaded = false;
    bool m_complete = false;
    QFutureWatcher<Loaded> m_watcher;
};

} // namespace konsolosstore
