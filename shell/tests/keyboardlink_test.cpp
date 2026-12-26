// KeyboardLink against a pseudo terminal: a keyboard as sold, and one with Konsolos's addition.
#include "keyboardlink.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <cstdlib>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

class KeyboardLinkTest : public QObject
{
    Q_OBJECT

private:
    int m_keyboard = -1;
    int m_open = -1;        // keeps what was written when the link closes its end
    QTemporaryDir m_dir;

    void say(const QByteArray &text) { QCOMPARE(::write(m_keyboard, text.constData(), size_t(text.size())), ssize_t(text.size())); }
    QByteArray heard()
    {
        char data[4096];
        const ssize_t n = ::read(m_keyboard, data, sizeof data);
        return n > 0 ? QByteArray(data, n) : QByteArray();
    }
    // What arrives until it is this, or until time is up; it can come in pieces.
    QByteArray heardUntil(const QByteArray &wanted)
    {
        QByteArray got;
        (void)QTest::qWaitFor([&] { got += heard(); return got.size() >= wanted.size(); }, 5000);
        return got;
    }
    int kept() const { return QSettings(m_dir.filePath(QStringLiteral("k.conf")), QSettings::IniFormat)
                                  .value(QStringLiteral("display/brightness"), -1).toInt(); }

private slots:
    void init()
    {
        m_keyboard = ::posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
        QVERIFY(m_keyboard >= 0 && ::grantpt(m_keyboard) == 0 && ::unlockpt(m_keyboard) == 0);
        qputenv("KONSOLOS_KEYBOARD_PORT", ::ptsname(m_keyboard));
        m_open = ::open(::ptsname(m_keyboard), O_RDWR | O_NOCTTY);
        QVERIFY(m_open >= 0);
        qputenv("KONSOLOS_CONFIG", m_dir.filePath(QStringLiteral("k.conf")).toUtf8());
        QFile::remove(m_dir.filePath(QStringLiteral("k.conf")));
    }
    void cleanup()
    {
        ::close(m_open);
        ::close(m_keyboard);
    }

    void asSold()
    {
        KeyboardLink link;
        QSignalSpy light(&link, &KeyboardLink::brightnessKeyUsed);
        QByteArray got;
        QTRY_VERIFY((got += heard()).contains("KONSOLOS 1\n"));
        // The first line comes after the title of the terminal, and in two pieces.
        say("\x1b]0;code.py | 10.0.0\x1b\\bl_pwm: 65");
        say("53\r\n");
        QTRY_COMPARE(link.brightness(), 90);
        QCOMPARE(light.size(), 1);
        say("bl_pwm: 65535\r\n");
        QTRY_COMPARE(link.brightness(), 0);
        say("ad_pwm: 32767\r\n");
        QTest::qWait(100);
        QCOMPARE(link.brightness(), 0);
        QCOMPARE(light.size(), 2);
        // It cannot be told, and nothing it prints is sent back to it.
        QVERIFY(!link.canSet());
        link.setBrightness(40);
        QTest::qWait(3500);
        got += heard();
        QCOMPARE(got, QByteArray("KONSOLOS 1\nKONSOLOS 1\nKONSOLOS 1\n"));
        QCOMPARE(kept(), -1);
    }

    void withTheAddition()
    {
        {
            KeyboardLink link;
            QByteArray got;
            QTRY_VERIFY((got += heard()).contains("KONSOLOS 1\n"));
            say("konsolos_link: 5000\r\n");
            QTRY_VERIFY(link.canSet());
            QCOMPARE(link.brightness(), 92);
            QCOMPARE(heard(), QByteArray());
            link.setBrightness(40);
            link.setBrightness(3);          // still readable
            QCOMPARE(link.brightness(), 10);
            QCOMPARE(heardUntil(QByteArray("BL 40\nBL 10\n")), QByteArray("BL 40\nBL 10\n"));
            say("bl_pwm: 26212\r\n");
            QTRY_COMPARE(link.brightness(), 60);
            QSignalSpy screen(&link, &KeyboardLink::screenKeyUsed);
            say("konsolos_link screen key\r\n");
            QTRY_COMPARE(screen.size(), 1);
            heard();
            link.setBacklight(false);
            link.setBacklight(true);
            QCOMPARE(heardUntil("SCREEN 0\nSCREEN 1\n"), QByteArray("SCREEN 0\nSCREEN 1\n"));
        }
        QCOMPARE(kept(), 60);
        QCOMPARE(heardUntil("KONSOLOS 0\n"), QByteArray("KONSOLOS 0\n"));

        // The next session brings it back, and again when the keyboard restarts.
        KeyboardLink link;
        QByteArray got;
        QTRY_VERIFY((got += heard()).contains("KONSOLOS 1\n"));
        say("konsolos_link: 5000\r\n");
        QCOMPARE(heardUntil(QByteArray("BL 60\n")), QByteArray("BL 60\n"));
        say("konsolos_link ready\r\n");
        got.clear();
        QTRY_VERIFY((got += heard()).contains("KONSOLOS 1\n"));
        say("konsolos_link: 5000\r\n");
        QCOMPARE(heardUntil(QByteArray("BL 60\n")), QByteArray("BL 60\n"));
        QCOMPARE(link.brightness(), 60);
    }

    void letsGoOfThePort()
    {
        qputenv("XDG_RUNTIME_DIR", m_dir.path().toUtf8());
        KeyboardLink link;
        QByteArray got;
        QTRY_VERIFY((got += heard()).contains("KONSOLOS 1\n"));
        say("konsolos_link: 5000\r\n");
        QTRY_VERIFY(link.canSet());
        QFile busy(m_dir.filePath(QStringLiteral("konsolos-keyboard")));
        QVERIFY(busy.open(QIODevice::WriteOnly));
        busy.close();
        QTRY_VERIFY(!link.canSet());
        heard();
        QTest::qWait(1500);
        QCOMPARE(heard(), QByteArray());
        QVERIFY(busy.remove());
        got.clear();
        QTRY_VERIFY((got += heard()).contains("KONSOLOS 1\n"));
        qunsetenv("XDG_RUNTIME_DIR");
    }

    // Its reset button pressed twice leaves the keyboard at a Python prompt, sending no keys.
    void leavesSafeMode()
    {
        qputenv("XDG_RUNTIME_DIR", m_dir.path().toUtf8());
        const auto restarts = [this] {
            QTest::qWait(300);
            return heard().count("m.reset()");
        };
        QFile busy(m_dir.filePath(QStringLiteral("konsolos-keyboard")));
        KeyboardLink link;
        const auto openAgain = [&] {
            QVERIFY(busy.open(QIODevice::WriteOnly));
            busy.close();
            QTest::qWait(1200);         // some file watchers are slow to tell
            heard();
            QVERIFY(busy.remove());
            QByteArray got;
            QTRY_VERIFY((got += heard()).contains("KONSOLOS 1\n"));
        };
        QByteArray got;
        QTRY_VERIFY((got += heard()).contains("KONSOLOS 1\n"));
        say("\x1b]0;REPL | 10.0.0\x1b\\");
        QCOMPARE(restarts(), 1);
        say(">>> ");                        // once is enough
        QCOMPARE(restarts(), 0);

        // The prompt alone will do, but a keyboard that keeps coming back like this is let be.
        for (const int wanted : {1, 1, 0}) {
            openAgain();
            say("SyntaxError: invalid syntax\r\n>>> ");
            QCOMPARE(restarts(), wanted);
        }
        // One that has answered since then is helped again.
        say("\r\nkonsolos_link: 5000\r\n");
        QTRY_VERIFY(link.canSet());
        openAgain();
        say(">>> ");
        QCOMPARE(restarts(), 1);
        qunsetenv("XDG_RUNTIME_DIR");
    }

    void findsThePort()
    {
        const auto device = [this](const QString &name, const QByteArray &product) {
            const QString usb = m_dir.filePath(QStringLiteral("usb/") + name);
            QVERIFY(QDir().mkpath(usb + QStringLiteral("/if0")));
            QVERIFY(QDir().mkpath(m_dir.filePath(QStringLiteral("tty/") + name)));
            const QByteArray values[][2] = {{"idVendor", "1209\n"}, {"idProduct", "0001\n"}, {"product", product + '\n'}};
            for (const auto &v : values) {
                QFile file(usb + QLatin1Char('/') + QString::fromLatin1(v[0]));
                QVERIFY(file.open(QIODevice::WriteOnly));
                file.write(v[1]);
            }
            QVERIFY(QFile::link(usb + QStringLiteral("/if0"), m_dir.filePath(QStringLiteral("tty/") + name + QStringLiteral("/device"))));
        };
        device(QStringLiteral("ttyACM0"), "Some other board");
        QCOMPARE(KeyboardLink::findPort(m_dir.filePath(QStringLiteral("tty"))), QString());
        device(QStringLiteral("ttyACM1"), "My Custom Pico");
        QCOMPARE(KeyboardLink::findPort(m_dir.filePath(QStringLiteral("tty"))), QStringLiteral("/dev/ttyACM1"));
    }

    // The addition itself, run by an ordinary Python with a stand-in keyboard.
    void theAddition()
    {
        const QString python = QStandardPaths::findExecutable(QStringLiteral("python3"));
        if (python.isEmpty())
            QSKIP("no python3");
        QProcess p;
        p.start(python, {QStringLiteral(KONSOLOS_LINK_TEST), QStringLiteral(KONSOLOS_LINK)});
        QVERIFY(p.waitForFinished(20000));
        QVERIFY2(p.exitCode() == 0, p.readAllStandardError().constData());
    }
};

QTEST_GUILESS_MAIN(KeyboardLinkTest)
#include "keyboardlink_test.moc"
