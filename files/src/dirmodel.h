#pragma once

#include <QDir>
#include <QAbstractListModel>
#include <QDateTime>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QTimer>

class QProcess;

namespace konsolosfiles {

QString formatSizeText(qint64 bytes, bool isDir);
QString formatModifiedText(const QDateTime &when,
                           const QDateTime &now = QDateTime::currentDateTime());
QString permissionsText(const QString &path);
QHash<QString, QString> parseGitPorcelainZ(const QByteArray &raw);

class DirModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY showHiddenChanged)
    Q_PROPERTY(QString sortKey READ sortKey WRITE setSortKey NOTIFY sortKeyChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int markedCount READ markedCount NOTIFY markedChanged)
    Q_PROPERTY(qint64 markedSize READ markedSize NOTIFY markedChanged)
    Q_PROPERTY(QString homePath READ homePath CONSTANT)
    Q_PROPERTY(QString gitBranch READ gitBranch NOTIFY gitBranchChanged)
    Q_PROPERTY(QStringList breadcrumb READ breadcrumb NOTIFY breadcrumbChanged)
    Q_PROPERTY(QString currentName READ currentName WRITE setCurrentName NOTIFY currentNameChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        PathRole,
        IsDirRole,
        SizeRole,
        SizeTextRole,
        ModifiedRole,
        ModifiedTextRole,
        GitStatusRole,
        MarkedRole,
        MimeRole,
        IsLinkRole,
        PermissionsRole,
        OwnerRole
    };
    Q_ENUM(Roles)

    explicit DirModel(QObject *parent = nullptr);
    ~DirModel() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString path() const { return m_path; }
    void setPath(const QString &path);
    bool showHidden() const { return m_showHidden; }
    void setShowHidden(bool on);
    QString sortKey() const { return m_sortKey; }
    void setSortKey(const QString &key);
    int count() const { return rowCount(); }
    int markedCount() const;
    qint64 markedSize() const;
    QString homePath() const { return QDir::homePath(); }
    QString gitBranch() const { return m_gitBranch; }
    QStringList breadcrumb() const;
    QString currentName() const { return m_currentName; }
    void setCurrentName(const QString &name);
    bool loading() const { return m_loading; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void mark(int row, bool on);
    Q_INVOKABLE void toggleMark(int row);
    Q_INVOKABLE void clearMarks();
    Q_INVOKABLE QStringList markedPaths() const;
    Q_INVOKABLE void cdUp();
    Q_INVOKABLE int indexOfName(const QString &name) const;

signals:
    void pathChanged();
    void showHiddenChanged();
    void sortKeyChanged();
    void countChanged();
    void markedChanged();
    void gitBranchChanged();
    void breadcrumbChanged();
    void currentNameChanged();
    void loadingChanged();

private:
    struct Entry {
        QString name;
        QString path;
        QString mime;
        QString permissions;
        QString owner;
        QString gitStatus;
        QDateTime modified;
        qint64 size = 0;
        bool isDir = false;
        bool isLink = false;
        bool marked = false;
    };

    static QList<Entry> readEntries(const QString &path, bool showHidden,
                                    const QStringList &netMounts, bool *ok);
    static void sortEntries(QList<Entry> &entries, const QString &key);

    void reload();
    void applyLoaded(QList<Entry> entries, bool valid);
    void startAsyncLoad(quint64 generation, const QString &path, bool showHidden,
                        const QString &sortKey);
    void setLoading(bool on);
    void updateWatcher();
    void startGitStatus();
    void applyGitStatus();

    QList<Entry> m_entries;
    QString m_path;
    QString m_sortKey = QStringLiteral("name");
    bool m_showHidden = false;
    QSet<QString> m_marks;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_currentName;
    QString m_gitBranch;
    QString m_repoRoot;
    QHash<QString, QString> m_gitMap;
    QProcess *m_git = nullptr;
    QStringList m_netMounts;
    quint64 m_generation = 0;
    bool m_onNetwork = false;
    bool m_loading = false;
};

} // namespace konsolosfiles
