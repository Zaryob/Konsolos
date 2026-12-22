#ifndef KONSOLOSTERM_TERMINALSESSION_H
#define KONSOLOSTERM_TERMINALSESSION_H

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include <memory>

#include "vtscreen.h"

class QProcess;
class QSocketNotifier;
class QTcpSocket;
class QTimer;
class SshSessionInfo;

namespace konsolosterm {
class Pty;
}

class TerminalSession : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QStringList command READ command WRITE setCommand NOTIFY commandChanged)
    Q_PROPERTY(QString workingDirectory READ workingDirectory WRITE setWorkingDirectory NOTIFY workingDirectoryChanged)
    Q_PROPERTY(QString sshHost READ sshHost WRITE setSshHost NOTIFY sshHostChanged)
    Q_PROPERTY(SshSessionInfo *sshInfo READ sshInfo CONSTANT)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)
    Q_PROPERTY(bool ended READ isEnded NOTIFY endedChanged)
    Q_PROPERTY(int exitCode READ exitCode NOTIFY finished)
    Q_PROPERTY(int rows READ rows NOTIFY sizeChanged)
    Q_PROPERTY(int columns READ columns NOTIFY sizeChanged)
    Q_PROPERTY(bool altScreen READ altScreen NOTIFY altScreenChanged)
    Q_PROPERTY(int scrollbackSize READ scrollbackSize NOTIFY screenChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    Q_PROPERTY(QString cwd READ cwd NOTIFY cwdChanged)
    Q_PROPERTY(QString displayCwd READ displayCwd NOTIFY displayCwdChanged)
    Q_PROPERTY(QString modeName READ modeName NOTIFY modeNameChanged)
    Q_PROPERTY(int lastExitCode READ lastExitCode NOTIFY lastExitCodeChanged)
    Q_PROPERTY(QString lastCommand READ lastCommand NOTIFY commandFinished)
    Q_PROPERTY(qint64 lastDurationMs READ lastDurationMs NOTIFY lastDurationMsChanged)
    Q_PROPERTY(bool commandRunning READ commandRunning NOTIFY commandRunningChanged)
    Q_PROPERTY(QString gitBranch READ gitBranch NOTIFY gitBranchChanged)
    Q_PROPERTY(int gitAhead READ gitAhead NOTIFY gitAheadChanged)
    Q_PROPERTY(int gitBehind READ gitBehind NOTIFY gitBehindChanged)
    Q_PROPERTY(bool stickyCtrl READ stickyCtrl WRITE setStickyCtrl NOTIFY stickyCtrlChanged)
    Q_PROPERTY(bool stickyAlt READ stickyAlt WRITE setStickyAlt NOTIFY stickyAltChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY appearanceChanged)
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY appearanceChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY appearanceChanged)
    Q_PROPERTY(QString cursorStyle READ cursorStyle WRITE setCursorStyle NOTIFY appearanceChanged)
    Q_PROPERTY(bool reconnecting READ isReconnecting NOTIFY reconnectStateChanged)
    Q_PROPERTY(int reconnectAttempt READ reconnectAttempt NOTIFY reconnectStateChanged)
    Q_PROPERTY(int reconnectMax READ reconnectMax NOTIFY reconnectStateChanged)
    Q_PROPERTY(int reconnectInSeconds READ reconnectInSeconds NOTIFY reconnectStateChanged)

public:
    explicit TerminalSession(QObject *parent = nullptr);
    ~TerminalSession() override;

    QStringList command() const { return m_command; }
    void setCommand(const QStringList &command);

    QString workingDirectory() const { return m_workingDirectory; }
    void setWorkingDirectory(const QString &directory);

    QString sshHost() const { return m_sshHost; }
    void setSshHost(const QString &host);
    SshSessionInfo *sshInfo() const { return m_sshInfo; }

    QString title() const { return m_title; }
    bool isRunning() const { return m_running; }
    bool isEnded() const { return m_ended; }
    int exitCode() const { return m_exitCode; }
    int rows() const { return m_rows; }
    int columns() const { return m_columns; }
    bool altScreen() const;
    int scrollbackSize() const;
    QString errorString() const { return m_errorString; }

    QString cwd() const { return m_cwd; }
    QString displayCwd() const { return m_displayCwd; }
    QString modeName() const { return m_modeName; }
    int lastExitCode() const { return m_lastExitCode; }
    // Command line of the last finished command (shell integration, OSC 133).
    QString lastCommand() const { return m_lastCommand; }
    // Output of the last command, at most maxLines lines from its end. Without
    // shell integration it falls back to the lines above the cursor.
    Q_INVOKABLE QString lastOutput(int maxLines = 40) const;
    qint64 lastDurationMs() const { return m_lastDurationMs; }
    bool commandRunning() const { return m_commandRunning; }
    QString gitBranch() const { return m_gitBranch; }
    int gitAhead() const { return m_gitAhead; }
    int gitBehind() const { return m_gitBehind; }
    bool stickyCtrl() const { return m_stickyCtrl; }
    void setStickyCtrl(bool enabled);
    bool stickyAlt() const { return m_stickyAlt; }
    void setStickyAlt(bool enabled);

    QString fontFamily() const { return m_fontFamily; }
    void setFontFamily(const QString &family);
    int fontSize() const { return m_fontSize; }
    void setFontSize(int size);
    QString theme() const { return m_theme; }
    void setTheme(const QString &theme);
    QString cursorStyle() const { return m_cursorStyle; }
    void setCursorStyle(const QString &style);

    bool isReconnecting() const { return m_reconnecting; }
    int reconnectAttempt() const { return m_reconnectAttempt; }
    int reconnectMax() const;
    int reconnectInSeconds() const { return m_reconnectInSeconds; }

    void setCurrentTab(bool current);
    void setTabVisible(bool visible);
    bool isCurrentTab() const { return m_currentTab; }
    bool isTabVisible() const { return m_tabVisible; }

    void setReconnectDelaysMs(const QList<int> &delays);
    void setReconnectMinRunMs(int ms);
    void setReconnectStableMs(int ms);
    void setReconnectReachabilityCheckEnabled(bool enabled);

    Q_INVOKABLE bool start();
    Q_INVOKABLE void resize(int rows, int columns);
    Q_INVOKABLE bool sendKey(int key, int modifiers, const QString &text);
    Q_INVOKABLE void sendText(const QString &text);
    Q_INVOKABLE void paste(const QString &text);
    Q_INVOKABLE void sendSpecial(const QString &name);
    Q_INVOKABLE void terminate();

    // When the process ends, writes a faint line to the screen and marks the tab as "ended".
    Q_INVOKABLE void showExitNotice(const QString &text);
    // Restarts the same command in the same tab with a clean screen.
    Q_INVOKABLE bool restart();

    Q_INVOKABLE void retryNow();
    Q_INVOKABLE void cancelReconnect();

    konsolosterm::VtScreen &screen() { return *m_screen; }
    const konsolosterm::VtScreen &screen() const { return *m_screen; }

    qint64 pid() const { return m_pid; }

signals:
    void commandChanged();
    void workingDirectoryChanged();
    void sshHostChanged();
    void titleChanged();
    void runningChanged();
    void endedChanged();
    void sizeChanged();
    void altScreenChanged();
    void errorStringChanged();
    void screenChanged();
    void bell();
    void finished(int exitCode);
    void closeRequested();
    void cwdChanged();
    void displayCwdChanged();
    void modeNameChanged();
    void lastExitCodeChanged();
    void lastDurationMsChanged();
    void commandRunningChanged();
    void gitBranchChanged();
    void gitAheadChanged();
    void gitBehindChanged();
    void stickyCtrlChanged();
    void stickyAltChanged();
    void appearanceChanged();
    void commandFinished();
    void reconnectStateChanged();

private:
    struct GitCacheEntry {
        QString branch;
        int ahead = 0;
        int behind = 0;
        QElapsedTimer stamp;
    };

    void onReadable();
    void handleEndOfStream();
    void pollReap();
    void finish(int code);
    void scheduleScreenChanged();
    void updateTitle();
    void updateProcessInfo();
    void updateModeName();
    void handleOsc(int command, const QString &payload);
    void setCwd(const QString &cwd);
    QString displayCwdFor(const QString &path) const;
    QString shellBaseName() const;
    void scheduleGitRefresh();
    void startGitRefresh();
    void applyGitResult(const QString &cwd, const QString &branch, int ahead, int behind);
    void setRunning(bool running);
    void setEnded(bool ended);
    bool handleEndedKey(int key, Qt::KeyboardModifiers modifiers, const QString &text);
    bool handleReconnectKey(int key, Qt::KeyboardModifiers modifiers, const QString &text);
    void setErrorString(const QString &message);
    QString fallbackTitle() const;
    QString shellName() const;
    void updateSshMonitor();
    bool restartInternal(bool clearScreen);
    void resetTerminalModes();
    bool handleReconnectAfterFinish(int code, qint64 runMs);
    void scheduleReconnect(int attempt);
    void attemptReconnect();
    void startReconnectReachabilityCheck();
    void startReconnectProcess();
    void reconnectAttemptFailed();
    void giveUpReconnect();
    void resetReconnectState();
    void setReconnecting(bool reconnecting);
    void setReconnectAttempt(int attempt);
    void setReconnectInSeconds(int seconds);
    void printReconnectNotice(int seconds, int attempt, int max);
    void showProcessEndedNotice();
    void abortReconnectProbe();

    std::unique_ptr<konsolosterm::Pty> m_pty;
    std::unique_ptr<konsolosterm::VtScreen> m_screen;
    QSocketNotifier *m_notifier = nullptr;
    QTimer *m_titleTimer = nullptr;
    QTimer *m_reapTimer = nullptr;
    QTimer *m_gitTimer = nullptr;
    QTimer *m_reconnectTimer = nullptr;
    QTimer *m_reconnectStableTimer = nullptr;
    QProcess *m_gitProcess = nullptr;
    QTcpSocket *m_reconnectSocket = nullptr;
    SshSessionInfo *m_sshInfo = nullptr;
    QHash<QString, GitCacheEntry> m_gitCache;
    QElapsedTimer m_reapElapsed;
    QElapsedTimer m_hangupElapsed;
    QElapsedTimer m_commandElapsed;
    QElapsedTimer m_runElapsed;
    QStringList m_command;
    QString m_workingDirectory;
    QString m_sshHost;
    QString m_title;
    QString m_errorString;
    QString m_cwd;
    QString m_displayCwd;
    QString m_modeName;
    QString m_gitBranch;
    QString m_gitPendingCwd;
    QString m_gitRunningCwd;
    QString m_fontFamily = QStringLiteral("JetBrains Mono");
    QString m_theme = QStringLiteral("night");
    QString m_cursorStyle = QStringLiteral("block");
    QList<int> m_reconnectDelaysMs{2000, 4000, 8000, 16000, 30000};
    qint64 m_pid = 0;
    int m_rows = 24;
    int m_columns = 80;
    int m_exitCode = 0;
    int m_lastExitCode = -1;
    qint64 m_lastDurationMs = -1;
    int m_gitAhead = 0;
    int m_gitBehind = 0;
    int m_fontSize = 13;
    int m_reconnectMinRunMs = 5000;
    int m_reconnectStableMs = 10000;
    int m_reconnectAttempt = 0;
    int m_reconnectInSeconds = 0;
    bool m_running = false;
    bool m_finishEmitted = false;
    bool m_hangupSent = false;
    bool m_killSent = false;
    bool m_screenPending = false;
    bool m_commandRunning = false;
    bool m_haveCommandStart = false;
    // Absolute line numbers (scrollback + row) used to find the last output.
    int m_promptEndRow = -1;
    int m_promptEndCol = 0;
    int m_outputStartAbs = -1;
    int m_outputEndAbs = -1;
    QString m_pendingCommand;
    QString m_lastCommand;
    bool m_osc7Seen = false;
    bool m_cwdRemote = false;   // OSC 7 reported the name of another machine
    bool m_stickyCtrl = false;
    bool m_stickyAlt = false;
    bool m_ended = false;
    bool m_reconnecting = false;
    bool m_currentTab = false;
    bool m_tabVisible = false;
    bool m_reconnectCheckReachable = true;
};

#endif
