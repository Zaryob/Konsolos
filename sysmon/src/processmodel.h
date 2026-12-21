#pragma once

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QString>
#include <QTimer>

namespace konsolossysmon {

class ProcessModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString sortKey READ sortKey WRITE setSortKey NOTIFY sortKeyChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    enum Role {
        PidRole = Qt::UserRole + 1,
        NameRole,
        CommandRole,
        UserRole,
        CpuRole,
        MemoryBytesRole,
        MemoryTextRole,
        OwnRole,
        DisplayRole
    };
    Q_ENUM(Role)

    explicit ProcessModel(const QString &rootPath = QStringLiteral("/"),
                          QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_totalCount; }

    QString sortKey() const { return m_sortKey; }
    void setSortKey(const QString &key);

    QString filter() const { return m_filter; }
    void setFilter(const QString &filter);

    bool active() const { return m_active; }
    void setActive(bool active);

    QString lastError() const { return m_lastError; }

    Q_INVOKABLE int indexOfPid(int pid) const;
    Q_INVOKABLE bool terminate(int pid);
    Q_INVOKABLE bool kill(int pid);
    Q_INVOKABLE bool renice(int pid, int delta);

public slots:
    void refresh();
    void cycleSort();

signals:
    void countChanged();
    void sortKeyChanged();
    void filterChanged();
    void activeChanged();
    void lastErrorChanged();

private:
    struct Row {
        int pid = -1;
        QString name;
        QString display;
        QString command;
        QString user;
        double cpu = 0.0;
        qint64 memoryBytes = 0;
        int uid = -1;
        quint64 ticks = 0;
    };

    void rebuild();
    void applySort(QList<Row> &rows) const;
    bool matches(const Row &row) const;
    const Row *findRow(int pid) const;
    QString userName(int uid) const;
    QString memoryText(qint64 bytes) const;
    void setLastError(const QString &error);

    QString m_rootPath;
    QList<Row> m_allRows;
    QList<Row> m_rows;
    QHash<int, quint64> m_prevTicks;
    mutable QHash<int, QString> m_userCache;
    QElapsedTimer m_clock;
    QTimer m_timer;
    int m_totalCount = 0;
    QString m_sortKey = QStringLiteral("cpu");
    QString m_filter;
    bool m_active = false;
    QString m_lastError;
};

} // namespace konsolossysmon
