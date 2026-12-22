#include "terminaltabs.h"

#include <QModelIndex>

TerminalTabs::TerminalTabs(QObject *parent)
    : QAbstractListModel(parent)
{
}

TerminalTabs::~TerminalTabs() = default;

int TerminalTabs::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return int(m_sessions.size());
}

QVariant TerminalTabs::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_sessions.size())
        return {};

    TerminalSession *session = m_sessions.at(index.row());
    switch (role) {
    case SessionRole:
        return QVariant::fromValue(session);
    case TitleRole:
        return session->title();
    case NumberRole:
        return index.row() + 1;
    case SshHostRole:
        return session->sshHost();
    case RunningRole:
        return session->isRunning();
    case ReconnectingRole:
        return session->isReconnecting();
    case EndedRole:
        return session->isEnded();
    default:
        break;
    }
    return {};
}

QHash<int, QByteArray> TerminalTabs::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles.insert(SessionRole, QByteArrayLiteral("session"));
    roles.insert(TitleRole, QByteArrayLiteral("title"));
    roles.insert(NumberRole, QByteArrayLiteral("number"));
    roles.insert(SshHostRole, QByteArrayLiteral("sshHost"));
    roles.insert(RunningRole, QByteArrayLiteral("running"));
    roles.insert(ReconnectingRole, QByteArrayLiteral("reconnecting"));
    roles.insert(EndedRole, QByteArrayLiteral("ended"));
    return roles;
}

void TerminalTabs::setCurrentIndex(int index)
{
    int next = index;
    if (next < -1)
        next = -1;
    if (next >= m_sessions.size())
        next = m_sessions.isEmpty() ? -1 : int(m_sessions.size()) - 1;
    if (next == m_currentIndex)
        return;

    if (TerminalSession *oldSession = currentSession()) {
        oldSession->setCurrentTab(false);
        oldSession->setTabVisible(false);
    }

    m_currentIndex = next;

    if (TerminalSession *newSession = currentSession()) {
        newSession->setCurrentTab(true);
        newSession->setTabVisible(m_viewVisible);
    }

    emit currentIndexChanged();
}

TerminalSession *TerminalTabs::currentSession() const
{
    return sessionAt(m_currentIndex);
}

void TerminalTabs::setRows(int rows)
{
    // Very small values come from an unfinished layout; keep the previous ones.
    if (rows < 2 || rows == m_rows)
        return;
    m_rows = rows;
    emit sizeHintChanged();
}

void TerminalTabs::setColumns(int columns)
{
    if (columns < 2 || columns == m_columns)
        return;
    m_columns = columns;
    emit sizeHintChanged();
}

void TerminalTabs::setViewVisible(bool visible)
{
    if (m_viewVisible == visible)
        return;
    m_viewVisible = visible;
    updateCurrentSessionMonitor();
    emit viewVisibleChanged();
}

void TerminalTabs::updateCurrentSessionMonitor()
{
    if (TerminalSession *session = currentSession())
        session->setTabVisible(m_viewVisible);
}

int TerminalTabs::newTab(const QStringList &command, const QString &sshHost,
                         const QString &workingDirectory)
{
    auto *session = new TerminalSession(this);
    session->setCommand(command);
    session->setWorkingDirectory(workingDirectory);
    session->setSshHost(sshHost);
    session->resize(m_rows, m_columns);

    connect(session, &TerminalSession::titleChanged, this, [this, session]() {
        const int row = int(m_sessions.indexOf(session));
        if (row >= 0)
            emit dataChanged(index(row), index(row), {TitleRole});
    });
    connect(session, &TerminalSession::runningChanged, this, [this, session]() {
        const int row = int(m_sessions.indexOf(session));
        if (row >= 0)
            emit dataChanged(index(row), index(row), {RunningRole});
    });
    connect(session, &TerminalSession::endedChanged, this, [this, session]() {
        const int row = int(m_sessions.indexOf(session));
        if (row >= 0)
            emit dataChanged(index(row), index(row), {EndedRole});
    });
    connect(session, &TerminalSession::reconnectStateChanged, this, [this, session]() {
        const int row = int(m_sessions.indexOf(session));
        if (row >= 0)
            emit dataChanged(index(row), index(row), {ReconnectingRole, EndedRole});
    });
    connect(session, &TerminalSession::sshHostChanged, this, &TerminalTabs::hostsChanged);
    connect(session, &TerminalSession::finished, this, [this, session](int exitCode) {
        // If the user closed the tab, remove it without waiting.
        if (m_closing.remove(session)) {
            removeSession(session);
            return;
        }
        // The session has already written the notice about reconnecting or ending.
        if (session->isEnded() || session->isReconnecting())
            return;
        // An explicit command or an error: the tab stays so that it can be read.
        if (exitCode != 0 || !session->command().isEmpty()) {
            session->showExitNotice(
                TerminalTabs::tr("[süreç %1 koduyla bitti · Enter: kapat · R: yeniden]")
                    .arg(exitCode));
            return;
        }
        removeSession(session);
    });
    connect(session, &TerminalSession::closeRequested, this,
            [this, session]() { removeSession(session); });

    if (!session->start()) {
        const QString message = session->errorString();
        session->deleteLater();
        emit error(message);
        return -1;
    }

    const int row = int(m_sessions.size());
    beginInsertRows(QModelIndex(), row, row);
    m_sessions.append(session);
    endInsertRows();
    emit countChanged();
    setCurrentIndex(row);

    if (!sshHost.isEmpty())
        emit hostsChanged();
    return row;
}

void TerminalTabs::closeTab(int index)
{
    TerminalSession *session = sessionAt(index);
    if (!session)
        return;

    if (session->isReconnecting())
        session->cancelReconnect();

    if (!session->isRunning()) {
        removeSession(session);
        return;
    }
    m_closing.insert(session);
    session->terminate();
}

void TerminalTabs::next()
{
    const int total = int(m_sessions.size());
    if (total < 2)
        return;
    setCurrentIndex((m_currentIndex + 1) % total);
}

void TerminalTabs::previous()
{
    const int total = int(m_sessions.size());
    if (total < 2)
        return;
    const int current = m_currentIndex < 0 ? 0 : m_currentIndex;
    setCurrentIndex((current - 1 + total) % total);
}

TerminalSession *TerminalTabs::sessionAt(int index) const
{
    if (index < 0 || index >= m_sessions.size())
        return nullptr;
    return m_sessions.at(index);
}

int TerminalTabs::tabNumberForHost(const QString &host) const
{
    if (host.isEmpty())
        return 0;
    for (int row = 0; row < m_sessions.size(); ++row) {
        const TerminalSession *session = m_sessions.at(row);
        if (session->sshHost() == host && session->isRunning())
            return row + 1;
    }
    return 0;
}

void TerminalTabs::removeSession(TerminalSession *session)
{
    const int row = int(m_sessions.indexOf(session));
    if (row < 0)
        return;

    m_closing.remove(session);

    TerminalSession *current = currentSession();
    const bool currentRemoved = (current == session);
    if (currentRemoved) {
        session->setCurrentTab(false);
        session->setTabVisible(false);
        current = nullptr;
    }

    beginRemoveRows(QModelIndex(), row, row);
    m_sessions.removeAt(row);
    endRemoveRows();
    emit countChanged();
    session->deleteLater();

    if (row < m_sessions.size())
        emit dataChanged(index(row), index(int(m_sessions.size()) - 1), {NumberRole});

    // If the current session was not deleted, only its index shifts; its flags are kept.
    int next = -1;
    if (current)
        next = int(m_sessions.indexOf(current));
    else if (!m_sessions.isEmpty())
        next = qBound(0, row - 1, int(m_sessions.size()) - 1);

    if (current) {
        if (next != m_currentIndex) {
            m_currentIndex = next;
            emit currentIndexChanged();
        }
    } else if (currentRemoved) {
        // Set to -1 so that the new session is marked even if the index stays the same.
        m_currentIndex = -1;
        if (next >= 0)
            setCurrentIndex(next);
        else
            emit currentIndexChanged();
    } else if (next != m_currentIndex) {
        setCurrentIndex(next);
    }

    emit hostsChanged();
    if (m_sessions.isEmpty())
        emit lastTabClosed();
}
