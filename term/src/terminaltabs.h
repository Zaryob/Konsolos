#ifndef KONSOLOSTERM_TERMINALTABS_H
#define KONSOLOSTERM_TERMINALTABS_H

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include "terminalsession.h"

class TerminalTabs : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(TerminalSession *currentSession READ currentSession NOTIFY currentIndexChanged)
    Q_PROPERTY(int rows READ rows WRITE setRows NOTIFY sizeHintChanged)
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY sizeHintChanged)
    Q_PROPERTY(bool viewVisible READ isViewVisible WRITE setViewVisible NOTIFY viewVisibleChanged)

public:
    enum Roles {
        SessionRole = Qt::UserRole + 1,
        TitleRole,
        NumberRole,
        SshHostRole,
        RunningRole,
        ReconnectingRole,
        EndedRole
    };
    Q_ENUM(Roles)

    explicit TerminalTabs(QObject *parent = nullptr);
    ~TerminalTabs() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(m_sessions.size()); }

    int currentIndex() const { return m_currentIndex; }
    void setCurrentIndex(int index);
    TerminalSession *currentSession() const;

    int rows() const { return m_rows; }
    void setRows(int rows);
    int columns() const { return m_columns; }
    void setColumns(int columns);

    bool isViewVisible() const { return m_viewVisible; }
    void setViewVisible(bool visible);

    Q_INVOKABLE int newTab(const QStringList &command = {}, const QString &sshHost = {},
                           const QString &workingDirectory = {});
    Q_INVOKABLE void closeTab(int index);
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE TerminalSession *sessionAt(int index) const;
    Q_INVOKABLE int tabNumberForHost(const QString &host) const;

signals:
    void countChanged();
    void currentIndexChanged();
    void sizeHintChanged();
    void error(const QString &message);
    void lastTabClosed();
    void hostsChanged();
    void viewVisibleChanged();

private:
    void removeSession(TerminalSession *session);
    void updateCurrentSessionMonitor();

    QList<TerminalSession *> m_sessions;
    QSet<TerminalSession *> m_closing;
    int m_currentIndex = -1;
    int m_rows = 24;
    int m_columns = 80;
    bool m_viewVisible = false;
};

#endif
