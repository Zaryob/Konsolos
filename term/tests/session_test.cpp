#include <QtTest>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>

#include "keymap.h"
#include "sshsessioninfo.h"
#include "terminaltabs.h"
#include "terminalsession.h"
#include "vtscreen.h"

namespace {

#ifdef Q_OS_MACOS
const Qt::KeyboardModifiers kCtrlMod = Qt::MetaModifier;
#else
const Qt::KeyboardModifiers kCtrlMod = Qt::ControlModifier;
#endif

QString sendAndCapture(konsolosterm::VtScreen &vt, int key, Qt::KeyboardModifiers mods,
                       const QString &text, bool *handled = nullptr)
{
    QByteArray out;
    vt.onOutput = [&out](const char *data, size_t len) {
        out.append(data, static_cast<qsizetype>(len));
    };
    const bool sent = konsolosterm::sendQtKey(vt, key, mods, text);
    vt.onOutput = nullptr;
    if (handled)
        *handled = sent;
    return QString::fromUtf8(out);
}

bool hasLine(const TerminalSession &session, const QString &text)
{
    const konsolosterm::VtScreen &screen = session.screen();
    const int rows = screen.rows();
    for (int row = 0; row < rows; ++row) {
        if (QString::fromStdString(screen.lineText(row)).trimmed() == text)
            return true;
    }
    return false;
}

bool anyLineContains(const TerminalSession &session, const QString &text)
{
    const konsolosterm::VtScreen &screen = session.screen();
    for (int row = -screen.scrollbackSize(); row < screen.rows(); ++row) {
        const QString line = QString::fromStdString(screen.lineText(row)).simplified();
        if (line.contains(text))
            return true;
    }
    return false;
}

bool hasResultLine(const TerminalSession &session, const QString &suffix)
{
    const konsolosterm::VtScreen &screen = session.screen();
    const int rows = screen.rows();
    for (int row = 0; row < rows; ++row) {
        const QString line = QString::fromStdString(screen.lineText(row)).trimmed();
        if (line.endsWith(suffix) && !line.contains(QStringLiteral("echo")))
            return true;
    }
    return false;
}

QString writeExecutableScript(QTemporaryDir &dir, const QString &name, const QString &body)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return {};
    file.write("#!/bin/sh\n");
    file.write(body.toUtf8());
    file.close();
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                  | QFileDevice::ExeOwner | QFileDevice::ReadGroup
                                  | QFileDevice::ExeGroup | QFileDevice::ReadOther
                                  | QFileDevice::ExeOther);
    return path;
}

void configureFastReconnect(TerminalSession &session)
{
    session.setReconnectDelaysMs({20, 20, 20, 20, 20});
    session.setReconnectMinRunMs(80);
    session.setReconnectStableMs(150);
    session.setReconnectReachabilityCheckEnabled(false);
}

} // namespace

class SessionTest : public QObject
{
    Q_OBJECT

private slots:
    void keymap();
    void lastCommandAndOutput();
    void sessionEcho();
    void sessionInteractive();
    void sessionResize();
    void sessionTitle();
    void tabs();
    void tabsCloseCurrentFirstOfTwo();
    void tabsCloseCurrentFirstOfThree();
    void tabsCloseBeforeCurrent();
    void endedState();
    void osc7();
    void displayCwd();
    void osc133();
    void stickyCtrl();
    void sendSpecial();
    void gitBranch();
    void modeName();
    void bashIntegration();
    void sshInfoParsers();
    void sshReconnectSuccess();
    void sshReconnectEarlyExit();
    void sshReconnectOtherCode();
    void sshReconnectCancel();
    void sshReconnectCloseDuringWait();
    void sshReconnectCounterReset();
    void reconnectResetsModes();
    void reconnectKeepsOldText();
    void restartResetsModes();
};

void SessionTest::keymap()
{
    konsolosterm::VtScreen vt(24, 80);
    bool handled = false;

    QCOMPARE(sendAndCapture(vt, Qt::Key_Up, Qt::NoModifier, {}, &handled),
             QStringLiteral("\033[A"));
    QVERIFY(handled);

    QCOMPARE(sendAndCapture(vt, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"), &handled),
             QStringLiteral("\r"));
    QVERIFY(handled);

    QCOMPARE(sendAndCapture(vt, Qt::Key_C, kCtrlMod, {}, &handled), QStringLiteral("\x03"));
    QVERIFY(handled);

    QCOMPARE(sendAndCapture(vt, Qt::Key_unknown, Qt::NoModifier, QStringLiteral("ş"), &handled),
             QString::fromUtf8("ş"));
    QVERIFY(handled);

    QCOMPARE(sendAndCapture(vt, Qt::Key_X, Qt::AltModifier, QStringLiteral("x"), &handled),
             QStringLiteral("\033x"));
    QVERIFY(handled);

    QCOMPARE(sendAndCapture(vt, Qt::Key_Shift, Qt::ShiftModifier, {}, &handled), QString());
    QVERIFY(!handled);

    QCOMPARE(sendAndCapture(vt, Qt::Key_F5, Qt::NoModifier, {}, &handled),
             QStringLiteral("\033[15~"));
    QVERIFY(handled);

    QCOMPARE(sendAndCapture(vt, Qt::Key_Backtab, Qt::ShiftModifier, {}, &handled),
             QStringLiteral("\033[Z"));
    QVERIFY(handled);
}

void SessionTest::sessionEcho()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("printf 'merhaba\\n'; exit 3")});

    QSignalSpy finished(&session, &TerminalSession::finished);
    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);

    QCOMPARE(session.exitCode(), 3);
    QVERIFY(!session.isRunning());
    QCOMPARE(QString::fromStdString(session.screen().lineText(0)), QStringLiteral("merhaba"));
}

void SessionTest::sessionInteractive()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh")});

    QSignalSpy finished(&session, &TerminalSession::finished);
    QVERIFY(session.start());

    session.sendText(QStringLiteral("echo $((6*7))\n"));
    QTRY_VERIFY_WITH_TIMEOUT(hasResultLine(session, QStringLiteral("42")), 5000);

    // No directory given: the shell starts in $HOME.
    session.sendText(QStringLiteral("pwd\n"));
    QTRY_VERIFY_WITH_TIMEOUT(hasResultLine(session, QDir::homePath()), 5000);

    session.sendText(QStringLiteral("exit\n"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QVERIFY(!session.isRunning());
}

void SessionTest::sessionResize()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("sleep 0.3; stty size")});

    QSignalSpy finished(&session, &TerminalSession::finished);
    QVERIFY(session.start());

    session.resize(30, 100);
    QCOMPARE(session.rows(), 30);
    QCOMPARE(session.columns(), 100);

    QTRY_VERIFY_WITH_TIMEOUT(hasLine(session, QStringLiteral("30 100")), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
}

void SessionTest::sessionTitle()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("printf '\\033]0;baslik\\007'; sleep 0.5")});

    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(session.title(), QStringLiteral("baslik"), 5000);
}

void SessionTest::tabs()
{
    TerminalTabs tabs;
    QCOMPARE(tabs.count(), 0);

    const int first = tabs.newTab({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                                   QStringLiteral("sleep 0.2")});
    QCOMPARE(first, 0);

    const int second = tabs.newTab({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                                    QStringLiteral("sleep 5")},
                                   QStringLiteral("nas"));
    QCOMPARE(second, 1);
    QCOMPARE(tabs.count(), 2);
    QCOMPARE(tabs.currentIndex(), 1);
    QCOMPARE(tabs.tabNumberForHost(QStringLiteral("nas")), 2);

    // A tab with an explicit command stays readable even if it ends with code zero.
    TerminalSession *firstSession = tabs.sessionAt(0);
    QVERIFY(firstSession);
    QTRY_VERIFY_WITH_TIMEOUT(tabs.count() == 2 && !firstSession->isRunning(), 5000);
    QVERIFY(firstSession->isEnded());
    QVERIFY(anyLineContains(*firstSession, QStringLiteral("R: yeniden")));
    QCOMPARE(tabs.tabNumberForHost(QStringLiteral("nas")), 2);

    // Enter closes a tab that has ended.
    QVERIFY(firstSession->sendKey(Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r")));
    QTRY_COMPARE_WITH_TIMEOUT(tabs.count(), 1, 5000);
    QCOMPARE(tabs.tabNumberForHost(QStringLiteral("nas")), 1);
    QVERIFY(tabs.currentIndex() >= 0);
    QVERIFY(tabs.currentIndex() < tabs.count());

    QSignalSpy lastClosed(&tabs, &TerminalTabs::lastTabClosed);
    tabs.closeTab(0);
    QTRY_COMPARE_WITH_TIMEOUT(lastClosed.count(), 1, 5000);
    QCOMPARE(tabs.count(), 0);
}

void SessionTest::tabsCloseCurrentFirstOfTwo()
{
    TerminalTabs tabs;
    tabs.setViewVisible(true);

    QCOMPARE(tabs.newTab({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                          QStringLiteral("sleep 30")}), 0);
    QCOMPARE(tabs.newTab({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                          QStringLiteral("sleep 30")}), 1);

    TerminalSession *first = tabs.sessionAt(0);
    TerminalSession *second = tabs.sessionAt(1);
    QVERIFY(first && second);

    tabs.setCurrentIndex(0);
    QVERIFY(first->isCurrentTab());
    QVERIFY(first->isTabVisible());
    QVERIFY(!second->isCurrentTab());

    QSignalSpy changed(&tabs, &TerminalTabs::currentIndexChanged);
    tabs.closeTab(0);
    QTRY_COMPARE_WITH_TIMEOUT(tabs.count(), 1, 5000);

    // When the first tab closes, the remaining one must become current; the view must not be empty.
    QCOMPARE(tabs.currentIndex(), 0);
    QCOMPARE(tabs.currentSession(), second);
    QCOMPARE(changed.count(), 1);
    QVERIFY(second->isCurrentTab());
    QVERIFY(second->isTabVisible());
}

void SessionTest::tabsCloseCurrentFirstOfThree()
{
    TerminalTabs tabs;
    tabs.setViewVisible(true);

    for (int i = 0; i < 3; ++i) {
        QCOMPARE(tabs.newTab({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                              QStringLiteral("sleep 30")}), i);
    }

    TerminalSession *first = tabs.sessionAt(0);
    TerminalSession *second = tabs.sessionAt(1);
    TerminalSession *third = tabs.sessionAt(2);
    QVERIFY(first && second && third);

    tabs.setCurrentIndex(0);
    QVERIFY(first->isCurrentTab());

    QSignalSpy changed(&tabs, &TerminalTabs::currentIndexChanged);
    tabs.closeTab(0);
    QTRY_COMPARE_WITH_TIMEOUT(tabs.count(), 2, 5000);

    QCOMPARE(tabs.currentIndex(), 0);
    QCOMPARE(tabs.currentSession(), second);
    QCOMPARE(changed.count(), 1);
    QVERIFY(second->isCurrentTab());
    QVERIFY(second->isTabVisible());
    QVERIFY(!third->isCurrentTab());
    QVERIFY(!third->isTabVisible());
}

void SessionTest::tabsCloseBeforeCurrent()
{
    TerminalTabs tabs;
    tabs.setViewVisible(true);

    for (int i = 0; i < 3; ++i) {
        QCOMPARE(tabs.newTab({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                              QStringLiteral("sleep 30")}), i);
    }

    TerminalSession *first = tabs.sessionAt(0);
    TerminalSession *second = tabs.sessionAt(1);
    TerminalSession *third = tabs.sessionAt(2);
    QVERIFY(first && second && third);

    tabs.setCurrentIndex(1);
    QVERIFY(second->isCurrentTab());
    QVERIFY(second->isTabVisible());

    QSignalSpy changed(&tabs, &TerminalTabs::currentIndexChanged);
    tabs.closeTab(0);
    QTRY_COMPARE_WITH_TIMEOUT(tabs.count(), 2, 5000);

    // The index shifts, but the current session stays the same and keeps its flags.
    QCOMPARE(tabs.currentIndex(), 0);
    QCOMPARE(tabs.currentSession(), second);
    QCOMPARE(changed.count(), 1);
    QVERIFY(second->isCurrentTab());
    QVERIFY(second->isTabVisible());
    QVERIFY(!third->isCurrentTab());
    QVERIFY(!third->isTabVisible());

    // Closing a tab after the current session changes no index and emits no signal.
    tabs.closeTab(1);
    QTRY_COMPARE_WITH_TIMEOUT(tabs.count(), 1, 5000);
    QCOMPARE(tabs.currentIndex(), 0);
    QCOMPARE(tabs.currentSession(), second);
    QCOMPARE(changed.count(), 1);
    QVERIFY(second->isCurrentTab());
    QVERIFY(second->isTabVisible());
}

void SessionTest::endedState()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("printf 'x\\n'; exit 2")});

    QSignalSpy finished(&session, &TerminalSession::finished);
    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QVERIFY(!session.isRunning());
    QVERIFY(!session.isEnded());

    session.showExitNotice(QStringLiteral("[deneme · bitti]"));
    QVERIFY(session.isEnded());
    QVERIFY(anyLineContains(session, QStringLiteral("[deneme")));

    // After the end, keys do not go to the pty; Enter asks for the tab to be closed.
    QSignalSpy closeRequested(&session, &TerminalSession::closeRequested);
    QVERIFY(session.sendKey(Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r")));
    QCOMPARE(closeRequested.count(), 1);
    QVERIFY(session.isEnded());

    // "r" restarts the same command with a clean screen.
    QVERIFY(session.sendKey(Qt::Key_R, Qt::NoModifier, QStringLiteral("r")));
    QVERIFY(!session.isEnded());
    QVERIFY(session.isRunning());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
    QVERIFY(!session.isRunning());
}

void SessionTest::osc7()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("printf '\\033]7;file://h/tmp/a%%20b\\007'; sleep 1")});

    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(session.cwd(), QStringLiteral("/tmp/a b"), 5000);
}

void SessionTest::displayCwd()
{
    const QString home = qEnvironmentVariable("HOME");
    const QString script = QStringLiteral("printf '\\033]7;file://h%1/x\\007'; sleep 1").arg(home);

    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"), script});

    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(session.displayCwd(), QStringLiteral("~/x"), 5000);
}

void SessionTest::osc133()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("printf '\\033]133;C\\007'; sleep 0.3; "
                                       "printf '\\033]133;D;7\\007'; sleep 1")});

    QSignalSpy finished(&session, &TerminalSession::commandFinished);
    QVERIFY(session.start());

    QTRY_COMPARE_WITH_TIMEOUT(session.lastExitCode(), 7, 5000);
    QVERIFY(session.lastDurationMs() >= 250);
    QVERIFY(!session.commandRunning());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
}

void SessionTest::lastCommandAndOutput()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("printf 'old\\r\\npr$ \033]133;B\007tar xf a.zst\\r\\n\033]133;C\007';"
                                       "printf 'zstd: not found\\r\\nfatal\\r\\n';"
                                       "printf '\033]133;D;2\007pr$ '; sleep 1")});
    QSignalSpy finished(&session, &TerminalSession::commandFinished);
    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(session.lastExitCode(), 2);
    QCOMPARE(session.lastCommand(), QStringLiteral("tar xf a.zst"));
    QCOMPARE(session.lastOutput(40), QStringLiteral("zstd: not found\nfatal"));
    QCOMPARE(session.lastOutput(1), QStringLiteral("fatal"));
}

void SessionTest::stickyCtrl()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("stty raw -echo; head -c 1 | od -An -tx1; sleep 1")});

    QVERIFY(session.start());
    QTest::qWait(300);

    session.setStickyCtrl(true);
    QVERIFY(session.stickyCtrl());
    QVERIFY(session.sendKey(Qt::Key_C, Qt::NoModifier, QStringLiteral("c")));
    QVERIFY(!session.stickyCtrl());
    QTRY_VERIFY_WITH_TIMEOUT(anyLineContains(session, QStringLiteral("03")), 5000);
}

void SessionTest::sendSpecial()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("stty raw -echo; head -c 3 | od -An -tx1; sleep 1")});

    QVERIFY(session.start());
    QTest::qWait(300);

    session.sendSpecial(QStringLiteral("Up"));
    QTRY_VERIFY_WITH_TIMEOUT(anyLineContains(session, QStringLiteral("1b 5b 41")), 5000);
}

void SessionTest::gitBranch()
{
    const QString git = QStandardPaths::findExecutable(QStringLiteral("git"));
    if (git.isEmpty())
        QSKIP("git not found");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QStringList initArgs{QStringLiteral("init"), QStringLiteral("-q"),
                               QStringLiteral("-b"), QStringLiteral("dalim"), dir.path()};
    if (QProcess::execute(git, initArgs) != 0) {
        QCOMPARE(QProcess::execute(git, {QStringLiteral("init"), QStringLiteral("-q"), dir.path()}), 0);
        QCOMPARE(QProcess::execute(git, {QStringLiteral("-C"), dir.path(),
                                         QStringLiteral("checkout"), QStringLiteral("-q"),
                                         QStringLiteral("-b"), QStringLiteral("dalim")}), 0);
    }

    TerminalSession session;
    const QString script = QStringLiteral("printf '\\033]7;file://localhost%1\\007'; sleep 2").arg(dir.path());
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"), script});

    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(session.gitBranch(), QStringLiteral("dalim"), 5000);

    // A path reported by a remote shell is not looked up on this device.
    TerminalSession remote;
    const QString foreign = QStringLiteral("printf '\\033]7;file://baska-makine%1\\007'; sleep 2")
                                .arg(dir.path());
    remote.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"), foreign});
    QVERIFY(remote.start());
    QTRY_COMPARE_WITH_TIMEOUT(remote.cwd(), dir.path(), 5000);
    QTest::qWait(800);
    QVERIFY(remote.gitBranch().isEmpty());
}

void SessionTest::modeName()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"), QStringLiteral("sleep 1")});

    QVERIFY(session.start());
    QTRY_VERIFY_WITH_TIMEOUT(!session.modeName().isEmpty(), 5000);

    TerminalSession ssh;
    ssh.setSshHost(QStringLiteral("nas"));
    ssh.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"), QStringLiteral("sleep 1")});
    QVERIFY(ssh.start());
    QCOMPARE(ssh.modeName(), QStringLiteral("SSH"));
}

void SessionTest::bashIntegration()
{
    if (!QFileInfo::exists(QStringLiteral("/bin/bash")))
        QSKIP("/bin/bash not found");

    qputenv("SHELL", "/bin/bash");
    qunsetenv("PROMPT_COMMAND");
    qunsetenv("PS0");
    qunsetenv("KONSOLOS_TERM_NO_INTEGRATION");

    TerminalSession session;
    session.setCommand({});
    QVERIFY(session.start());

    session.sendText(QStringLiteral("cd /\n"));
    QTRY_COMPARE_WITH_TIMEOUT(session.cwd(), QStringLiteral("/"), 5000);

    session.sendText(QStringLiteral("false\n"));
    QTRY_COMPARE_WITH_TIMEOUT(session.lastExitCode(), 1, 5000);

    session.sendText(QStringLiteral("exit\n"));
}

void SessionTest::sshInfoParsers()
{
    const QString output = QStringLiteral(
        "user admin\n"
        "hostname 192.168.1.20\n"
        "port 22\n"
        "identityfile ~/.ssh/id_missing\n"
        "identityfile ~/.ssh/id_ed25519\n"
        "localforward 8080 localhost:80\n"
        "remotecommand tmux new -A -s pt35\n"
        "proxyjump bastion\n");

    const konsolosterm::SshGInfo info = konsolosterm::parseSshGOutput(output);
    QCOMPARE(info.user, QStringLiteral("admin"));
    QCOMPARE(info.hostname, QStringLiteral("192.168.1.20"));
    QCOMPARE(info.port, 22);
    QCOMPARE(info.target(), QStringLiteral("admin@192.168.1.20"));
    QVERIFY(info.hasProxy());
    QCOMPARE(konsolosterm::sshForwardSummary(info.localForwards),
             QStringLiteral("L 8080 → 80"));
    QCOMPARE(konsolosterm::sshTmuxName(info.remoteCommand), QStringLiteral("pt35"));

    const QString label = konsolosterm::sshKeyLabel(
        info.identityFiles,
        [](const QString &path) { return path.endsWith(QStringLiteral("id_ed25519")); });
    QCOMPARE(label, QStringLiteral("ed25519"));
}

void SessionTest::sshReconnectSuccess()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString counter = dir.filePath(QStringLiteral("count"));
    const QString script = writeExecutableScript(dir, QStringLiteral("fake-ssh.sh"),
        QStringLiteral("n=$(cat \"$1\" 2>/dev/null || echo 0)\n"
                       "n=$((n + 1))\n"
                       "printf '%s' \"$n\" > \"$1\"\n"
                       "if [ \"$n\" -eq 1 ]; then sleep 0.12; exit 255; fi\n"
                       "sleep 30\n"));
    QVERIFY(!script.isEmpty());

    TerminalSession session;
    session.setSshHost(QStringLiteral("fake"));
    session.setCommand({script, counter});
    configureFastReconnect(session);
    QSignalSpy finished(&session, &TerminalSession::finished);

    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(session.isRunning() && !session.isReconnecting(), 2000);
    QVERIFY(!session.isEnded());
}

void SessionTest::sshReconnectEarlyExit()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString script = writeExecutableScript(dir, QStringLiteral("fake-ssh.sh"),
        QStringLiteral("sleep 0.02; exit 255\n"));
    QVERIFY(!script.isEmpty());

    TerminalSession session;
    session.setSshHost(QStringLiteral("fake"));
    session.setCommand({script});
    session.setReconnectDelaysMs({20, 20, 20, 20, 20});
    session.setReconnectMinRunMs(200);
    session.setReconnectReachabilityCheckEnabled(false);
    QSignalSpy finished(&session, &TerminalSession::finished);

    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2000);
    QTest::qWait(250);
    QCOMPARE(finished.count(), 1);
    QVERIFY(!session.isReconnecting());
    QVERIFY(!session.isRunning());
}

void SessionTest::sshReconnectOtherCode()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString script = writeExecutableScript(dir, QStringLiteral("fake-ssh.sh"),
        QStringLiteral("sleep 0.15; exit 1\n"));
    QVERIFY(!script.isEmpty());

    TerminalSession session;
    session.setSshHost(QStringLiteral("fake"));
    session.setCommand({script});
    session.setReconnectDelaysMs({20, 20, 20, 20, 20});
    session.setReconnectMinRunMs(50);
    session.setReconnectReachabilityCheckEnabled(false);
    QSignalSpy finished(&session, &TerminalSession::finished);

    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2000);
    QTest::qWait(250);
    QCOMPARE(finished.count(), 1);
    QVERIFY(!session.isReconnecting());
}

void SessionTest::sshReconnectCancel()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString script = writeExecutableScript(dir, QStringLiteral("fake-ssh.sh"),
        QStringLiteral("sleep 0.1; exit 255\n"));
    QVERIFY(!script.isEmpty());

    TerminalSession session;
    session.setSshHost(QStringLiteral("fake"));
    session.setCommand({script});
    session.setReconnectDelaysMs({5000, 5000, 5000, 5000, 5000});
    session.setReconnectMinRunMs(50);
    session.setReconnectReachabilityCheckEnabled(false);
    QSignalSpy finished(&session, &TerminalSession::finished);

    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2000);
    QVERIFY(session.isReconnecting());
    QCOMPARE(session.reconnectInSeconds(), 5);

    session.cancelReconnect();
    QVERIFY(!session.isReconnecting());
    QVERIFY(session.isEnded());
    QVERIFY(anyLineContains(session, QStringLiteral("süreç 255")));
}

void SessionTest::sshReconnectCloseDuringWait()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString counter = dir.filePath(QStringLiteral("count"));
    const QString script = writeExecutableScript(dir, QStringLiteral("fake-ssh.sh"),
        QStringLiteral("n=$(cat \"$1\" 2>/dev/null || echo 0)\n"
                       "n=$((n + 1))\n"
                       "printf '%s' \"$n\" > \"$1\"\n"
                       "sleep 0.15; exit 255\n"));
    QVERIFY(!script.isEmpty());

    TerminalTabs tabs;
    const int row = tabs.newTab({script, counter}, QStringLiteral("fake"));
    QVERIFY(row >= 0);

    TerminalSession *session = tabs.sessionAt(row);
    QVERIFY(session);
    session->setReconnectDelaysMs({5000, 5000, 5000, 5000, 5000});
    session->setReconnectMinRunMs(50);
    session->setReconnectReachabilityCheckEnabled(false);

    QSignalSpy finished(session, &TerminalSession::finished);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2000);
    QVERIFY(session->isReconnecting());

    tabs.closeTab(row);
    QTRY_COMPARE_WITH_TIMEOUT(tabs.count(), 0, 2000);
    QTest::qWait(100);
}

void SessionTest::sshReconnectCounterReset()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString counter = dir.filePath(QStringLiteral("count"));
    const QString script = writeExecutableScript(dir, QStringLiteral("fake-ssh.sh"),
        QStringLiteral("n=$(cat \"$1\" 2>/dev/null || echo 0)\n"
                       "n=$((n + 1))\n"
                       "printf '%s' \"$n\" > \"$1\"\n"
                       "if [ \"$n\" -eq 1 ]; then sleep 0.12; exit 255; fi\n"
                       "if [ \"$n\" -eq 2 ]; then sleep 0.3; exit 255; fi\n"
                       "sleep 30\n"));
    QVERIFY(!script.isEmpty());

    TerminalSession session;
    session.setSshHost(QStringLiteral("fake"));
    session.setCommand({script, counter});
    session.setReconnectDelaysMs({20, 20, 20, 20, 20});
    session.setReconnectMinRunMs(80);
    session.setReconnectStableMs(100);
    session.setReconnectReachabilityCheckEnabled(false);
    QSignalSpy finished(&session, &TerminalSession::finished);

    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(session.isRunning() && !session.isReconnecting(), 2000);
    QTRY_COMPARE_WITH_TIMEOUT(session.reconnectAttempt(), 0, 1000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(session.isRunning() && !session.isReconnecting(), 2000);
}

void SessionTest::reconnectResetsModes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString counter = dir.filePath(QStringLiteral("count"));
    const QString script = writeExecutableScript(dir, QStringLiteral("fake-ssh.sh"),
        QStringLiteral("n=$(cat \"$1\" 2>/dev/null || echo 0)\n"
                       "n=$((n + 1))\n"
                       "printf '%s' \"$n\" > \"$1\"\n"
                       "if [ \"$n\" -eq 1 ]; then\n"
                       "  i=1\n"
                       "  while [ \"$i\" -le 30 ]; do printf 'satir-%s\\n' \"$i\"; i=$((i + 1)); done\n"
                       "  printf '\\033[?1049h\\033[?1000h\\033[?1002h\\033[?1003h\\033[?1006h"
                       "\\033[?2004h\\033[?1h\\033[?25l'\n"
                       "  sleep 0.12\n"
                       "  exit 255\n"
                       "fi\n"
                       "sleep 30\n"));
    QVERIFY(!script.isEmpty());

    TerminalSession session;
    session.setSshHost(QStringLiteral("fake"));
    session.setCommand({script, counter});
    configureFastReconnect(session);
    QSignalSpy finished(&session, &TerminalSession::finished);

    QVERIFY(session.start());
    QTRY_VERIFY_WITH_TIMEOUT(session.altScreen(), 2000);
    QVERIFY(session.screen().mouseMode() > 0);

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(session.isRunning() && !session.isReconnecting(), 3000);

    // The dead program's modes are turned off; the normal screen's text and history stay.
    QVERIFY(!session.altScreen());
    QCOMPARE(session.screen().mouseMode(), 0);
    QVERIFY(session.screen().scrollbackSize() > 0);
    QVERIFY(anyLineContains(session, QStringLiteral("satir-30")));
}

// A session dropped on the normal screen: new text goes below the old, not over it.
void SessionTest::reconnectKeepsOldText()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString counter = dir.filePath(QStringLiteral("count"));
    const QString script = writeExecutableScript(dir, QStringLiteral("fake-ssh.sh"),
        QStringLiteral("n=$(cat \"$1\" 2>/dev/null || echo 0)\n"
                       "n=$((n + 1))\n"
                       "printf '%s' \"$n\" > \"$1\"\n"
                       "echo \"oturum-$n\"\n"
                       "if [ \"$n\" -eq 1 ]; then sleep 0.12; exit 255; fi\n"
                       "sleep 30\n"));
    QVERIFY(!script.isEmpty());

    TerminalSession session;
    session.setSshHost(QStringLiteral("fake"));
    session.setCommand({script, counter});
    configureFastReconnect(session);

    QVERIFY(session.start());
    QTRY_VERIFY_WITH_TIMEOUT(anyLineContains(session, QStringLiteral("oturum-2")), 5000);
    QVERIFY(anyLineContains(session, QStringLiteral("oturum-1")));
}

void SessionTest::restartResetsModes()
{
    TerminalSession session;
    session.setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                        QStringLiteral("printf '\\033[?1049h\\033[?1000h\\033[?1002h"
                                       "\\033[?1003h\\033[?1006h\\033[?2004h\\033[?1h"
                                       "\\033[?25l'; sleep 0.15; exit 2")});

    QSignalSpy finished(&session, &TerminalSession::finished);
    QVERIFY(session.start());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QVERIFY(!session.isRunning());
    QVERIFY(session.altScreen());
    QVERIFY(session.screen().mouseMode() > 0);

    session.showExitNotice(QStringLiteral("[deneme · bitti]"));
    QVERIFY(session.restart());
    QVERIFY(!session.altScreen());
    QCOMPARE(session.screen().mouseMode(), 0);
    QVERIFY(session.isRunning());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
}

QTEST_MAIN(SessionTest)
#include "session_test.moc"
