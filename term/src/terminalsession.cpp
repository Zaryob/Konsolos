#include "terminalsession.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QtGlobal>

#ifdef Q_OS_UNIX
#include <csignal>
#include <sys/types.h>
#endif

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "gitguard.h"
#include "keymap.h"
#include "ptyprocess.h"
#include "sshsessioninfo.h"
#include "terminalthemes.h"
#include "themestore.h"

namespace {

void parseGitStatus(const QString &text, QString *branch, int *ahead, int *behind)
{
    QString head;
    QString oid;

    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        if (line.startsWith(QLatin1String("# branch.head "))) {
            head = line.mid(14);
        } else if (line.startsWith(QLatin1String("# branch.oid "))) {
            oid = line.mid(13);
        } else if (line.startsWith(QLatin1String("# branch.ab "))) {
            const QStringList parts = line.mid(12).split(QLatin1Char(' '), Qt::SkipEmptyParts);
            for (const QString &part : parts) {
                if (part.startsWith(QLatin1Char('+'))) {
                    bool ok = false;
                    const int value = part.mid(1).toInt(&ok);
                    if (ok)
                        *ahead = value;
                } else if (part.startsWith(QLatin1Char('-'))) {
                    bool ok = false;
                    const int value = part.mid(1).toInt(&ok);
                    if (ok)
                        *behind = value;
                }
            }
        }
    }

    if (head == QLatin1String("(detached)")) {
        *branch = oid.left(7);
    } else if (!head.isEmpty() && head != QLatin1String("(unknown)")) {
        *branch = head;
    } else {
        branch->clear();
    }
}

// The last part of the path; "~" and "/" stay as they are.
QString lastPathComponent(const QString &path)
{
    if (path.isEmpty())
        return QString();
    if (path == QLatin1String("~") || !path.contains(QLatin1Char('/')))
        return path;

    qsizetype end = path.size();
    while (end > 1 && path.at(end - 1) == QLatin1Char('/'))
        --end;

    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'), end - 1);
    const QString name = slash < 0 ? path.left(end) : path.mid(slash + 1, end - slash - 1);
    return name.isEmpty() ? QStringLiteral("/") : name;
}

#ifdef Q_OS_LINUX
// The contents of /proc/<pid>/comm.
QString processName(qint64 pid)
{
    if (pid <= 0)
        return QString();
    QFile comm(QStringLiteral("/proc/%1/comm").arg(pid));
    if (!comm.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(comm.readAll()).trimmed();
}
#endif

} // namespace

TerminalSession::TerminalSession(QObject *parent)
    : QObject(parent)
    , m_screen(std::make_unique<konsolosterm::VtScreen>(24, 80))
    , m_sshInfo(new SshSessionInfo(this))
{
    connect(ThemeStore::instance(), &ThemeStore::changed, this, [this] {
        if (m_theme != QLatin1String(konsolosterm::systemThemeId))
            return;
        m_screen->setPalette(konsolosterm::terminalTheme(m_theme).palette);
        emit appearanceChanged();
        emit screenChanged();
    });
    m_screen->onOutput = [this](const char *data, size_t len) {
        if (m_pty)
            m_pty->write(data, len);
    };
    m_screen->onDamage = [this]() { scheduleScreenChanged(); };
    m_screen->onTitle = [this](const std::string &) { updateTitle(); };
    m_screen->onOsc = [this](int command, const std::string &payload) {
        handleOsc(command, QString::fromStdString(payload));
    };
    m_screen->onBell = [this]() { emit bell(); };
    m_screen->onAltScreen = [this](bool) { emit altScreenChanged(); };

    m_titleTimer = new QTimer(this);
    m_titleTimer->setInterval(1000);
    connect(m_titleTimer, &QTimer::timeout, this, &TerminalSession::updateTitle);

    m_reapTimer = new QTimer(this);
    m_reapTimer->setInterval(20);
    connect(m_reapTimer, &QTimer::timeout, this, &TerminalSession::pollReap);

    m_gitTimer = new QTimer(this);
    m_gitTimer->setSingleShot(true);
    m_gitTimer->setInterval(300);
    connect(m_gitTimer, &QTimer::timeout, this, &TerminalSession::startGitRefresh);

    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, &TerminalSession::attemptReconnect);

    m_reconnectStableTimer = new QTimer(this);
    m_reconnectStableTimer->setSingleShot(true);
    connect(m_reconnectStableTimer, &QTimer::timeout, this, [this]() {
        if (m_reconnectAttempt == 0)
            return;
        m_reconnectAttempt = 0;
        if (m_reconnectInSeconds != 0) {
            m_reconnectInSeconds = 0;
        }
        emit reconnectStateChanged();
    });

    updateModeName();
}

TerminalSession::~TerminalSession()
{
    if (m_titleTimer)
        m_titleTimer->stop();
    if (m_reapTimer)
        m_reapTimer->stop();
    if (m_gitTimer)
        m_gitTimer->stop();
    if (m_reconnectTimer)
        m_reconnectTimer->stop();
    if (m_reconnectStableTimer)
        m_reconnectStableTimer->stop();
    abortReconnectProbe();
    if (m_gitProcess) {
        m_gitProcess->kill();
        m_gitProcess = nullptr;
    }
    if (m_notifier) {
        m_notifier->setEnabled(false);
        delete m_notifier;
        m_notifier = nullptr;
    }
    m_screen->onOutput = nullptr;
    m_screen->onOsc = nullptr;
    if (m_pty)
        m_pty->hangup();
}

void TerminalSession::setCommand(const QStringList &command)
{
    if (m_command == command)
        return;
    m_command = command;
    emit commandChanged();
}

void TerminalSession::setWorkingDirectory(const QString &directory)
{
    if (m_workingDirectory == directory)
        return;
    m_workingDirectory = directory;
    emit workingDirectoryChanged();
}

void TerminalSession::setSshHost(const QString &host)
{
    if (m_sshHost == host)
        return;
    m_sshHost = host;
    m_sshInfo->setAlias(host);
    emit sshHostChanged();
    updateSshMonitor();
    updateTitle();
}

void TerminalSession::setStickyCtrl(bool enabled)
{
    if (m_stickyCtrl == enabled)
        return;
    m_stickyCtrl = enabled;
    emit stickyCtrlChanged();
}

void TerminalSession::setStickyAlt(bool enabled)
{
    if (m_stickyAlt == enabled)
        return;
    m_stickyAlt = enabled;
    emit stickyAltChanged();
}

void TerminalSession::setFontFamily(const QString &family)
{
    if (m_fontFamily == family)
        return;
    m_fontFamily = family;
    emit appearanceChanged();
}

void TerminalSession::setFontSize(int size)
{
    const int value = qBound(11, size, 17);
    if (m_fontSize == value)
        return;
    m_fontSize = value;
    emit appearanceChanged();
}

void TerminalSession::setTheme(const QString &theme)
{
    if (m_theme == theme)
        return;
    m_theme = theme;
    m_screen->setPalette(konsolosterm::terminalTheme(theme).palette);
    emit appearanceChanged();
    emit screenChanged();
}

void TerminalSession::setCursorStyle(const QString &style)
{
    const QString value = (style == QLatin1String("bar")) ? QStringLiteral("bar")
                                                          : QStringLiteral("block");
    if (m_cursorStyle == value)
        return;
    m_cursorStyle = value;
    emit appearanceChanged();
}

int TerminalSession::reconnectMax() const
{
    return qMax(1, int(m_reconnectDelaysMs.size()));
}

void TerminalSession::setCurrentTab(bool current)
{
    if (m_currentTab == current)
        return;
    m_currentTab = current;
    updateSshMonitor();
}

void TerminalSession::setTabVisible(bool visible)
{
    if (m_tabVisible == visible)
        return;
    m_tabVisible = visible;
    updateSshMonitor();
}

void TerminalSession::setReconnectDelaysMs(const QList<int> &delays)
{
    if (delays.isEmpty())
        return;

    QList<int> values;
    for (int delay : delays) {
        if (delay < 0)
            delay = 0;
        values.append(delay);
        if (values.size() == 5)
            break;
    }
    if (values == m_reconnectDelaysMs)
        return;
    m_reconnectDelaysMs = values;
    emit reconnectStateChanged();
}

void TerminalSession::setReconnectMinRunMs(int ms)
{
    m_reconnectMinRunMs = qMax(0, ms);
}

void TerminalSession::setReconnectStableMs(int ms)
{
    m_reconnectStableMs = qMax(0, ms);
}

void TerminalSession::setReconnectReachabilityCheckEnabled(bool enabled)
{
    m_reconnectCheckReachable = enabled;
}

bool TerminalSession::altScreen() const
{
    return m_screen->altScreen();
}

int TerminalSession::scrollbackSize() const
{
    return m_screen->scrollbackSize();
}

bool TerminalSession::start()
{
    if (m_running)
        return true;
    if (m_pty)
        return false;

    std::vector<std::string> argv;
    argv.reserve(static_cast<size_t>(m_command.size()));
    for (const QString &arg : m_command)
        argv.push_back(arg.toStdString());

    std::vector<std::string> extraEnv;
    extraEnv.emplace_back("KONSOLOS_TERM=1");

    const QString shellProgram = m_command.isEmpty()
                                     ? qEnvironmentVariable("SHELL")
                                     : m_command.first();
    const bool isBash = QFileInfo(shellProgram).fileName() == QStringLiteral("bash");
    if (isBash
        && qEnvironmentVariableIsEmpty("PROMPT_COMMAND")
        && qEnvironmentVariableIsEmpty("PS0")
        && !qEnvironmentVariableIsSet("KONSOLOS_TERM_NO_INTEGRATION")) {
        extraEnv.emplace_back("PS0=\x1b]133;C\x07");
        extraEnv.emplace_back(
            "PROMPT_COMMAND=__k=$?; printf '\\033]133;D;%s\\007\\033]7;file://%s%s\\007' \"$__k\" \"${HOSTNAME:-}\" \"$PWD\"");
    }

    // The home folder is used instead of an empty or missing directory.
    QString directory = m_workingDirectory;
    if (directory.isEmpty() || !QFileInfo(directory).isDir())
        directory = QDir::homePath();

    auto pty = std::make_unique<konsolosterm::Pty>();
    std::string error;
    const std::string cwd = directory.toStdString();

    if (!pty->start(argv, m_rows, m_columns, extraEnv, cwd, &error)) {
        setErrorString(tr("Başlatılamadı: %1").arg(QString::fromStdString(error)));
        return false;
    }

    m_pty = std::move(pty);
    m_pid = m_pty->pid();
    m_runElapsed.start();

    m_notifier = new QSocketNotifier(m_pty->fd(), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this]() { onReadable(); });

    if (!m_sshHost.isEmpty())
        m_sshInfo->beginSession();

    setRunning(true);
    m_titleTimer->start();
    updateTitle();
    return true;
}

void TerminalSession::resize(int rows, int columns)
{
    if (rows < 1 || columns < 1)
        return;
    if (rows == m_rows && columns == m_columns)
        return;
    m_rows = rows;
    m_columns = columns;
    m_screen->resize(rows, columns);
    if (m_pty)
        m_pty->resize(rows, columns);
    emit sizeChanged();
}

bool TerminalSession::sendKey(int key, int modifiers, const QString &text)
{
    if (m_reconnecting) {
        handleReconnectKey(key, Qt::KeyboardModifiers(modifiers), text);
        return true;
    }
    if (m_ended)
        return handleEndedKey(key, Qt::KeyboardModifiers(modifiers), text);

    Qt::KeyboardModifiers mods = Qt::KeyboardModifiers(modifiers);
#ifdef Q_OS_MACOS
    const Qt::KeyboardModifiers ctrlMask = Qt::MetaModifier;
#else
    const Qt::KeyboardModifiers ctrlMask = Qt::ControlModifier;
#endif

    if (m_stickyCtrl)
        mods |= ctrlMask;
    if (m_stickyAlt)
        mods |= Qt::AltModifier;

    const bool sent = konsolosterm::sendQtKey(*m_screen, key, mods, text);
    if (!sent)
        return false;

    const bool pureModifier = key == Qt::Key_Shift || key == Qt::Key_Control
                              || key == Qt::Key_Alt || key == Qt::Key_Meta;
    if (!pureModifier && (m_stickyCtrl || m_stickyAlt)) {
        if (m_stickyCtrl) {
            m_stickyCtrl = false;
            emit stickyCtrlChanged();
        }
        if (m_stickyAlt) {
            m_stickyAlt = false;
            emit stickyAltChanged();
        }
    }
    return true;
}

bool TerminalSession::handleEndedKey(int key, Qt::KeyboardModifiers modifiers,
                                     const QString &text)
{
    // After the end, keys do not go to the pty.
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        emit closeRequested();
        return true;
    }

    const bool plain = (modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
                       == 0;
    const bool restartKey = key == Qt::Key_R
                            || text.compare(QLatin1String("r"), Qt::CaseInsensitive) == 0;
    if (plain && restartKey) {
        restart();
        return true;
    }
    return true;
}

bool TerminalSession::handleReconnectKey(int key, Qt::KeyboardModifiers modifiers,
                                         const QString &text)
{
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        retryNow();
        return true;
    }

    const bool plain = (modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
                       == 0;
    const bool cancel = key == Qt::Key_Escape
                        || (plain && text.compare(QLatin1String("b"), Qt::CaseInsensitive) == 0);
    if (cancel)
        cancelReconnect();
    return true;
}

void TerminalSession::sendText(const QString &text)
{
    if (m_reconnecting || m_ended || !m_pty || text.isEmpty())
        return;
    const QByteArray utf8 = text.toUtf8();
    m_pty->write(utf8.constData(), static_cast<size_t>(utf8.size()));
}

void TerminalSession::paste(const QString &text)
{
    if (m_reconnecting || text.isEmpty())
        return;
    m_screen->paste(text.toStdString());
}

void TerminalSession::sendSpecial(const QString &name)
{
    int key = Qt::Key_unknown;
    QString text;

    if (name == QLatin1String("Esc")) {
        key = Qt::Key_Escape;
    } else if (name == QLatin1String("Tab")) {
        key = Qt::Key_Tab;
    } else if (name == QLatin1String("Left")) {
        key = Qt::Key_Left;
    } else if (name == QLatin1String("Right")) {
        key = Qt::Key_Right;
    } else if (name == QLatin1String("Up")) {
        key = Qt::Key_Up;
    } else if (name == QLatin1String("Down")) {
        key = Qt::Key_Down;
    } else if (name == QLatin1String("Enter")) {
        key = Qt::Key_Return;
    } else if (name == QLatin1String("PgUp")) {
        key = Qt::Key_PageUp;
    } else if (name == QLatin1String("PgDn")) {
        key = Qt::Key_PageDown;
    } else if (name == QLatin1String("Home")) {
        key = Qt::Key_Home;
    } else if (name == QLatin1String("End")) {
        key = Qt::Key_End;
    } else if (name.size() == 1) {
        const QChar c = name.at(0);
        if (c.unicode() < 0x80)
            key = c.toUpper().unicode();
        text = name;
    } else {
        return;
    }

    sendKey(key, Qt::NoModifier, text);
}

void TerminalSession::terminate()
{
    if (!m_pty || !m_running || m_finishEmitted)
        return;
    if (m_reapTimer && m_reapTimer->isActive())
        return;

    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
        m_notifier = nullptr;
    }

    m_pty->hangup();
    m_hangupSent = true;
    m_killSent = false;
    m_hangupElapsed.restart();
    m_reapElapsed.restart();
    m_reapTimer->start();
    pollReap();
}

void TerminalSession::showExitNotice(const QString &text)
{
    setEnded(true);

    // Faint line: "\r\n\x1b[2m[...]\x1b[0m\r\n"
    QByteArray notice;
    notice.reserve(text.size() + 16);
    notice.append("\r\n\x1b[2m", 7);
    notice.append(text.toUtf8());
    notice.append("\x1b[0m\r\n", 6);
    m_screen->feed(notice.constData(), static_cast<size_t>(notice.size()));
}

void TerminalSession::resetTerminalModes()
{
    // Turn off the modes left by a dead program: alternate screen, mouse tracking,
    // bracketed paste, application cursor keys, hidden cursor and character attributes.
    // 1049l only on the alternate screen: on the normal one it moves the cursor to the top,
    // and the new session would write over the old text.
    static const char kLeaveAlt[] = "\x1b[?1049l";
    if (m_screen->altScreen())
        m_screen->feed(kLeaveAlt, sizeof(kLeaveAlt) - 1);
    static const char kReset[] = "\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1006l"
                                 "\x1b[?2004l"
                                 "\x1b[?1l"
                                 "\x1b[?25h"
                                 "\x1b[0m";
    m_screen->feed(kReset, sizeof(kReset) - 1);
    scheduleScreenChanged();
}

bool TerminalSession::restart()
{
    resetReconnectState();
    return restartInternal(true);
}

bool TerminalSession::restartInternal(bool clearScreen)
{
    if (m_running)
        return false;
    if (!m_ended && !m_reconnecting)
        return false;

    if (m_reconnectTimer)
        m_reconnectTimer->stop();

    // The dead program's modes are turned off; the normal screen's text and history stay.
    resetTerminalModes();

    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
        m_notifier = nullptr;
    }
    if (m_reapTimer)
        m_reapTimer->stop();

    m_pty.reset();
    m_pid = 0;
    m_exitCode = 0;
    m_finishEmitted = false;
    m_hangupSent = false;
    m_killSent = false;
    m_haveCommandStart = false;
    setErrorString(QString());

    if (m_commandRunning) {
        m_commandRunning = false;
        emit commandRunningChanged();
    }

    if (clearScreen) {
        static const char kClear[] = "\x1b[0m\x1b[?25h\x1b[H\x1b[2J\x1b[3J";
        m_screen->feed(kClear, sizeof(kClear) - 1);
    }

    m_screen->onOutput = [this](const char *data, size_t len) {
        if (m_pty)
            m_pty->write(data, len);
    };

    setEnded(false);

    if (!start()) {
        if (!m_reconnecting) {
            setEnded(true);
            showExitNotice(m_errorString);
        }
        return false;
    }

    scheduleScreenChanged();
    return true;
}

void TerminalSession::onReadable()
{
    if (!m_notifier || !m_pty)
        return;

    char buffer[65536];
    const long maxPerTurn = 1024 * 1024;
    long total = 0;

    while (total < maxPerTurn) {
        const long got = m_pty->read(buffer, sizeof(buffer));
        if (got > 0) {
            m_screen->feed(buffer, static_cast<size_t>(got));
            total += got;
            continue;
        }
        if (got < 0) {
            handleEndOfStream();
            return;
        }
        break;
    }
}

void TerminalSession::handleEndOfStream()
{
    if (m_notifier)
        m_notifier->setEnabled(false);
    if (m_reapTimer && !m_reapTimer->isActive()) {
        m_reapElapsed.restart();
        m_hangupSent = false;
        m_killSent = false;
        m_reapTimer->start();
    }
    pollReap();
}

void TerminalSession::pollReap()
{
    if (!m_pty) {
        if (m_reapTimer)
            m_reapTimer->stop();
        return;
    }

    int status = 0;
    if (m_pty->reap(&status)) {
        if (m_reapTimer)
            m_reapTimer->stop();
        finish(status);
        return;
    }

    if (!m_reapElapsed.isValid())
        return;

    if (!m_hangupSent && m_reapElapsed.elapsed() >= 3000) {
        m_hangupSent = true;
        m_hangupElapsed.restart();
        m_pty->hangup();
    }

    if (m_hangupSent && !m_killSent && m_hangupElapsed.isValid()
        && m_hangupElapsed.elapsed() >= 2000) {
        m_killSent = true;
#ifdef Q_OS_UNIX
        if (m_pid > 0)
            ::kill(static_cast<pid_t>(m_pid), SIGKILL);
#endif
    }
}

void TerminalSession::finish(int code)
{
    if (m_finishEmitted)
        return;
    m_finishEmitted = true;
    m_exitCode = code;

    if (m_reapTimer)
        m_reapTimer->stop();
    if (m_titleTimer)
        m_titleTimer->stop();
    if (m_reconnectTimer)
        m_reconnectTimer->stop();
    if (m_reconnectStableTimer)
        m_reconnectStableTimer->stop();
    abortReconnectProbe();

    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
        m_notifier = nullptr;
    }
    m_screen->onOutput = nullptr;

    const qint64 runMs = m_runElapsed.isValid() ? m_runElapsed.elapsed() : -1;
    handleReconnectAfterFinish(code, runMs);
    setRunning(false);
    m_runElapsed.invalidate();
    emit finished(m_exitCode);
}

void TerminalSession::scheduleScreenChanged()
{
    if (m_screenPending)
        return;
    m_screenPending = true;
    QMetaObject::invokeMethod(
        this,
        [this]() {
            m_screenPending = false;
            emit screenChanged();
        },
        Qt::QueuedConnection);
}

void TerminalSession::setRunning(bool running)
{
    if (m_running == running)
        return;
    m_running = running;
    if (!m_running && m_titleTimer)
        m_titleTimer->stop();
    emit runningChanged();
    updateSshMonitor();
}

void TerminalSession::setEnded(bool ended)
{
    if (m_ended == ended)
        return;
    m_ended = ended;
    emit endedChanged();
}

void TerminalSession::setErrorString(const QString &message)
{
    if (m_errorString == message)
        return;
    m_errorString = message;
    emit errorStringChanged();
}

QString TerminalSession::shellBaseName() const
{
    // The name comes from the command if there is one, otherwise from $SHELL.
    const QString path = m_command.isEmpty() ? qEnvironmentVariable("SHELL")
                                             : m_command.first();
    if (path.isEmpty())
        return QStringLiteral("sh");
    return QFileInfo(path).fileName();
}

QString TerminalSession::shellName() const
{
    return shellBaseName();
}

QString TerminalSession::fallbackTitle() const
{
#ifdef Q_OS_LINUX
    // Another program in the foreground: only its name.
    if (m_pid > 0 && m_pty) {
        const qint64 fg = static_cast<qint64>(m_pty->foregroundPid());
        if (fg > 0 && fg != m_pid) {
            const QString name = processName(fg);
            if (!name.isEmpty())
                return name;
        }
    }
#endif

    // With a command, the title is the command's name; no cwd is added.
    if (!m_command.isEmpty()) {
        const QString base = QFileInfo(m_command.first()).fileName();
        return base.isEmpty() ? shellName() : base;
    }

    const QString name = shellName();
    if (m_pid <= 0)
        return name;

    QString display = m_displayCwd;
#ifdef Q_OS_LINUX
    if (display.isEmpty())
        display = displayCwdFor(QFile::symLinkTarget(QStringLiteral("/proc/%1/cwd").arg(m_pid)));
#endif

    // Shell title: "<shell> · <last part of the path>".
    const QString leaf = lastPathComponent(display);
    if (leaf.isEmpty())
        return name;
    return name + QStringLiteral(" · ") + leaf;
}

void TerminalSession::updateTitle()
{
    updateProcessInfo();

    QString next;
    const QString oscTitle = QString::fromStdString(m_screen->title()).trimmed();

    if (!oscTitle.isEmpty())
        next = oscTitle;
    else if (!m_sshHost.isEmpty())
        next = QStringLiteral("ssh ") + m_sshHost;
    else
        next = fallbackTitle();

    if (next == m_title)
        return;
    m_title = next;
    emit titleChanged();
}

void TerminalSession::handleOsc(int command, const QString &payload)
{
    if (command == 7) {
        if (!payload.startsWith(QLatin1String("file://")))
            return;
        const int slash = payload.indexOf(QLatin1Char('/'), 7);
        if (slash < 0)
            return;
        const QString path = QUrl::fromPercentEncoding(payload.mid(slash).toUtf8());
        if (path.isEmpty())
            return;
        m_osc7Seen = true;
        const QString host = payload.mid(7, slash - 7);
        m_cwdRemote = !host.isEmpty()
            && host.compare(QLatin1String("localhost"), Qt::CaseInsensitive) != 0
            && host.compare(QSysInfo::machineHostName(), Qt::CaseInsensitive) != 0;
        setCwd(path);
        return;
    }

    if (command != 133)
        return;

    if (payload == QLatin1String("A"))
        return;

    if (payload == QLatin1String("B")) {
        // The prompt ends here; the command is typed after this column.
        const auto cur = m_screen->cursor();
        m_promptEndRow = m_screen->scrollbackSize() + cur.row;
        m_promptEndCol = cur.col;
        return;
    }

    if (payload == QLatin1String("C")) {
        const auto cur = m_screen->cursor();
        const int sb = m_screen->scrollbackSize();
        m_pendingCommand.clear();
        if (m_promptEndRow >= 0) {
            const int row = m_promptEndRow - sb;
            const QString line = QString::fromStdString(m_screen->lineText(row));
            m_pendingCommand = line.mid(m_promptEndCol).trimmed();
        }
        m_promptEndRow = -1;
        // Bash sends C after the newline, so the cursor is usually at the start
        // of the first output line; otherwise output starts on the next line.
        m_outputStartAbs = sb + cur.row + (cur.col == 0 ? 0 : 1);
        m_outputEndAbs = -1;
        m_commandElapsed.restart();
        m_haveCommandStart = true;
        if (!m_commandRunning) {
            m_commandRunning = true;
            emit commandRunningChanged();
        }
        return;
    }

    if (payload == QLatin1String("D") || payload.startsWith(QLatin1String("D;"))) {
        const bool haveStart = m_haveCommandStart && m_commandElapsed.isValid();
        const qint64 duration = haveStart ? m_commandElapsed.elapsed() : -1;
        m_haveCommandStart = false;

        int code = 0;
        const QString arg = payload.section(QLatin1Char(';'), 1, 1);
        bool ok = false;
        const int parsed = arg.toInt(&ok);
        if (ok)
            code = parsed;

        if (m_lastDurationMs != duration) {
            m_lastDurationMs = duration;
            emit lastDurationMsChanged();
        }
        if (m_commandRunning) {
            m_commandRunning = false;
            emit commandRunningChanged();
        }
        if (m_lastExitCode != code) {
            m_lastExitCode = code;
            emit lastExitCodeChanged();
        }

        if (m_outputStartAbs >= 0) {
            const auto cur = m_screen->cursor();
            m_outputEndAbs = m_screen->scrollbackSize() + cur.row;
        }
        m_lastCommand = m_pendingCommand;
        emit commandFinished();
        updateModeName();
        scheduleGitRefresh();
    }
}

QString TerminalSession::lastOutput(int maxLines) const
{
    if (!m_screen || maxLines <= 0)
        return {};
    const int sb = m_screen->scrollbackSize();
    const int curAbs = sb + m_screen->cursor().row;
    int first = m_outputStartAbs;
    int end = m_outputEndAbs >= 0 ? m_outputEndAbs : curAbs;   // exclusive
    if (first < 0 || first > end) {
        // No shell integration: the lines above the cursor.
        end = curAbs;
        first = end - maxLines;
    }
    first = qMax(first, qMax(0, end - maxLines));
    QStringList lines;
    for (int abs = first; abs < end; ++abs) {
        const int row = abs - sb;
        if (row < -sb)
            continue;   // already dropped from the scrollback
        lines.append(QString::fromStdString(m_screen->lineText(row)).trimmed());
    }
    while (!lines.isEmpty() && lines.constLast().isEmpty())
        lines.removeLast();
    while (!lines.isEmpty() && lines.constFirst().isEmpty())
        lines.removeFirst();
    return lines.join(QLatin1Char('\n'));
}

void TerminalSession::setCwd(const QString &cwd)
{
    if (m_cwd == cwd)
        return;

    m_cwd = cwd;
    emit cwdChanged();

    const QString nextDisplay = displayCwdFor(cwd);
    if (m_displayCwd != nextDisplay) {
        m_displayCwd = nextDisplay;
        emit displayCwdChanged();
    }

    applyGitResult(cwd, QString(), 0, 0);
    scheduleGitRefresh();
}

QString TerminalSession::displayCwdFor(const QString &path) const
{
    if (path.isEmpty())
        return QString();

    QString home = qEnvironmentVariable("HOME");
    if (home.isEmpty())
        return path;
    if (home.size() > 1 && home.endsWith(QLatin1Char('/')))
        home.chop(1);

    if (path == home)
        return QStringLiteral("~");
    if (path.startsWith(home + QLatin1Char('/')))
        return QLatin1Char('~') + path.mid(home.size());
    return path;
}

void TerminalSession::updateProcessInfo()
{
    if (!m_osc7Seen) {
#ifdef Q_OS_LINUX
        if (m_pid > 0) {
            const QString path = QFile::symLinkTarget(QStringLiteral("/proc/%1/cwd").arg(m_pid));
            if (!path.isEmpty())
                setCwd(path);
        }
#endif
    }
    updateModeName();
}

void TerminalSession::updateModeName()
{
    QString fgName;
#ifdef Q_OS_LINUX
    if (m_pty && m_pid > 0) {
        const int fg = m_pty->foregroundPid();
        if (fg > 0) {
            QFile comm(QStringLiteral("/proc/%1/comm").arg(fg));
            if (comm.open(QIODevice::ReadOnly))
                fgName = QString::fromUtf8(comm.readAll()).trimmed();
        }
    }
#endif

    const QString shellBase = shellBaseName();
    QString next;
    if (!m_sshHost.isEmpty()
        || fgName.compare(QLatin1String("ssh"), Qt::CaseInsensitive) == 0) {
        next = QStringLiteral("SSH");
    } else if (!fgName.isEmpty() && fgName.compare(shellBase, Qt::CaseInsensitive) != 0) {
        next = fgName.toUpper();
    } else {
        next = shellBase.toUpper();
    }

    if (next.isEmpty())
        next = QStringLiteral("SH");
    if (next == m_modeName)
        return;
    m_modeName = next;
    emit modeNameChanged();
}

void TerminalSession::scheduleGitRefresh()
{
    if (!m_gitTimer)
        return;

    m_gitPendingCwd = m_cwd;
    if (m_cwd.isEmpty()) {
        m_gitTimer->stop();
        return;
    }
    m_gitTimer->start();
}

void TerminalSession::startGitRefresh()
{
    if (!m_gitTimer || m_gitProcess)
        return;

    const QString cwd = m_gitPendingCwd.isEmpty() ? m_cwd : m_gitPendingCwd;
    if (cwd.isEmpty())
        return;

    const auto cached = m_gitCache.constFind(cwd);
    if (cached != m_gitCache.constEnd() && cached->stamp.isValid()
        && cached->stamp.elapsed() < 5000) {
        applyGitResult(cwd, cached->branch, cached->ahead, cached->behind);
        return;
    }

    // A path reported by a remote shell is not looked up on this device, and git is not
    // started in a repository whose settings could run commands.
    if (m_cwdRemote || !m_sshHost.isEmpty())
        return;
    const QString gitDir = konsolos::findGitDir(cwd);
    if (gitDir.isEmpty() || !konsolos::gitConfigIsHarmless(gitDir)) {
        applyGitResult(cwd, QString(), 0, 0);
        return;
    }

    const QString git = QStandardPaths::findExecutable(QStringLiteral("git"));
    if (git.isEmpty())
        return;

    auto *process = new QProcess(this);
    m_gitProcess = process;
    m_gitRunningCwd = cwd;

    process->setProgram(git);
    process->setArguments(konsolos::gitSafeOptions()
                          + QStringList{QStringLiteral("-C"), cwd, QStringLiteral("status"),
                                        QStringLiteral("--porcelain=v2"), QStringLiteral("--branch"),
                                        QStringLiteral("--untracked-files=no"),
                                        QStringLiteral("--ignore-submodules=all")});

    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, process](int exitCode, QProcess::ExitStatus status) {
                if (m_gitProcess != process)
                    return;

                const QString doneCwd = m_gitRunningCwd;
                QString branch;
                int ahead = 0;
                int behind = 0;
                if (status == QProcess::NormalExit && exitCode == 0) {
                    parseGitStatus(QString::fromUtf8(process->readAllStandardOutput()),
                                   &branch, &ahead, &behind);
                }

                GitCacheEntry entry;
                entry.branch = branch;
                entry.ahead = ahead;
                entry.behind = behind;
                entry.stamp.start();
                m_gitCache.insert(doneCwd, entry);

                m_gitProcess = nullptr;
                m_gitRunningCwd.clear();
                process->deleteLater();

                if (doneCwd == m_cwd)
                    applyGitResult(doneCwd, branch, ahead, behind);
                else if (!m_cwd.isEmpty())
                    scheduleGitRefresh();
            });

    connect(process, &QProcess::errorOccurred, this,
            [this, process](QProcess::ProcessError error) {
                if (m_gitProcess != process || error != QProcess::FailedToStart)
                    return;

                const QString failedCwd = m_gitRunningCwd;
                m_gitProcess = nullptr;
                m_gitRunningCwd.clear();
                process->deleteLater();

                if (failedCwd == m_cwd)
                    applyGitResult(failedCwd, QString(), 0, 0);
                else if (!m_cwd.isEmpty())
                    scheduleGitRefresh();
            });

    process->start();
    QTimer::singleShot(2000, process, [process]() {
        if (process->state() != QProcess::NotRunning)
            process->kill();
    });
}

void TerminalSession::applyGitResult(const QString &cwd, const QString &branch,
                                     int ahead, int behind)
{
    if (cwd != m_cwd)
        return;

    if (m_gitBranch != branch) {
        m_gitBranch = branch;
        emit gitBranchChanged();
    }
    if (m_gitAhead != ahead) {
        m_gitAhead = ahead;
        emit gitAheadChanged();
    }
    if (m_gitBehind != behind) {
        m_gitBehind = behind;
        emit gitBehindChanged();
    }
}

void TerminalSession::updateSshMonitor()
{
    if (!m_sshInfo)
        return;
    m_sshInfo->setActive(m_currentTab && m_tabVisible && m_running && !m_sshHost.isEmpty());
}

bool TerminalSession::handleReconnectAfterFinish(int code, qint64 runMs)
{
    if (m_sshHost.isEmpty() || code != 255) {
        resetReconnectState();
        return false;
    }

    if (m_reconnectAttempt > 0 && runMs >= m_reconnectStableMs) {
        m_reconnectAttempt = 0;
        m_reconnectInSeconds = 0;
        emit reconnectStateChanged();
    }

    if (m_reconnectAttempt == 0) {
        if (runMs < m_reconnectMinRunMs) {
            resetReconnectState();
            return false;
        }
        scheduleReconnect(1);
        return true;
    }

    if (m_reconnectAttempt >= reconnectMax()) {
        giveUpReconnect();
        return false;
    }

    scheduleReconnect(m_reconnectAttempt + 1);
    return true;
}

void TerminalSession::scheduleReconnect(int attempt)
{
    if (attempt < 1)
        attempt = 1;
    if (attempt > reconnectMax()) {
        giveUpReconnect();
        return;
    }

    if (m_reconnectStableTimer)
        m_reconnectStableTimer->stop();

    setReconnectAttempt(attempt);
    setReconnecting(true);

    const int delay = m_reconnectDelaysMs.value(attempt - 1, m_reconnectDelaysMs.last());
    const int seconds = qMax(1, (delay + 999) / 1000);
    setReconnectInSeconds(seconds);
    printReconnectNotice(seconds, attempt, reconnectMax());
    m_reconnectTimer->start(delay);
}

void TerminalSession::attemptReconnect()
{
    if (!m_reconnecting)
        return;
    if (m_reconnectTimer)
        m_reconnectTimer->stop();

    if (m_reconnectCheckReachable && !m_sshInfo->hasProxy()) {
        startReconnectReachabilityCheck();
        return;
    }
    startReconnectProcess();
}

void TerminalSession::startReconnectReachabilityCheck()
{
    abortReconnectProbe();

    const QString host = m_sshInfo->hostname();
    const int port = m_sshInfo->port();
    if (host.isEmpty() || port <= 0) {
        reconnectAttemptFailed();
        return;
    }

    auto *socket = new QTcpSocket(this);
    m_reconnectSocket = socket;

    connect(socket, &QTcpSocket::connected, this, [this, socket]() {
        if (m_reconnectSocket != socket)
            return;
        m_reconnectSocket = nullptr;
        socket->abort();
        socket->deleteLater();
        startReconnectProcess();
    });

    connect(socket, &QTcpSocket::errorOccurred, this,
            [this, socket](QAbstractSocket::SocketError) {
                if (m_reconnectSocket != socket)
                    return;
                m_reconnectSocket = nullptr;
                socket->abort();
                socket->deleteLater();
                reconnectAttemptFailed();
            });

    QTimer::singleShot(1500, this, [this, socket]() {
        if (m_reconnectSocket != socket)
            return;
        m_reconnectSocket = nullptr;
        socket->abort();
        socket->deleteLater();
        reconnectAttemptFailed();
    });

    socket->connectToHost(host, static_cast<quint16>(port));
}

void TerminalSession::startReconnectProcess()
{
    abortReconnectProbe();
    if (!m_reconnecting)
        return;
    if (m_reconnectTimer)
        m_reconnectTimer->stop();

    if (!restartInternal(false)) {
        reconnectAttemptFailed();
        return;
    }

    setReconnecting(false);
    setReconnectInSeconds(0);
    if (m_reconnectStableTimer)
        m_reconnectStableTimer->start(m_reconnectStableMs);
}

void TerminalSession::reconnectAttemptFailed()
{
    if (!m_reconnecting)
        return;

    if (m_reconnectAttempt >= reconnectMax()) {
        giveUpReconnect();
        return;
    }
    scheduleReconnect(m_reconnectAttempt + 1);
}

void TerminalSession::giveUpReconnect()
{
    resetReconnectState();
    showProcessEndedNotice();
}

void TerminalSession::resetReconnectState()
{
    if (m_reconnectTimer)
        m_reconnectTimer->stop();
    if (m_reconnectStableTimer)
        m_reconnectStableTimer->stop();
    abortReconnectProbe();

    const bool changed = m_reconnecting || m_reconnectAttempt != 0 || m_reconnectInSeconds != 0;
    m_reconnecting = false;
    m_reconnectAttempt = 0;
    m_reconnectInSeconds = 0;
    if (changed)
        emit reconnectStateChanged();
}

void TerminalSession::setReconnecting(bool reconnecting)
{
    if (m_reconnecting == reconnecting)
        return;
    m_reconnecting = reconnecting;
    emit reconnectStateChanged();
}

void TerminalSession::setReconnectAttempt(int attempt)
{
    if (m_reconnectAttempt == attempt)
        return;
    m_reconnectAttempt = attempt;
    emit reconnectStateChanged();
}

void TerminalSession::setReconnectInSeconds(int seconds)
{
    if (m_reconnectInSeconds == seconds)
        return;
    m_reconnectInSeconds = seconds;
    emit reconnectStateChanged();
}

void TerminalSession::printReconnectNotice(int seconds, int attempt, int max)
{
    const QString text = tr("[bağlantı koptu · %1 sn sonra yeniden denenecek (%2/%3)]")
                             .arg(seconds)
                             .arg(attempt)
                             .arg(max);

    QByteArray notice;
    notice.append("\r\n\x1b[2m", 7);
    notice.append(text.toUtf8());
    notice.append("\x1b[0m\r\n", 6);
    m_screen->feed(notice.constData(), static_cast<size_t>(notice.size()));
    scheduleScreenChanged();
}

void TerminalSession::showProcessEndedNotice()
{
    showExitNotice(tr("[süreç %1 koduyla bitti · Enter: kapat · R: yeniden]").arg(m_exitCode));
}

void TerminalSession::retryNow()
{
    if (!m_reconnecting)
        return;
    if (m_reconnectTimer)
        m_reconnectTimer->stop();
    attemptReconnect();
}

void TerminalSession::cancelReconnect()
{
    if (!m_reconnecting)
        return;
    giveUpReconnect();
}

void TerminalSession::abortReconnectProbe()
{
    if (!m_reconnectSocket)
        return;
    QTcpSocket *socket = m_reconnectSocket;
    m_reconnectSocket = nullptr;
    socket->abort();
    socket->deleteLater();
}
