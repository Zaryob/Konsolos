#include "keyboardlink.h"

#include <QDir>
#include <QFile>
#include <QFileSystemWatcher>
#include <QSettings>
#include <QSocketNotifier>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

namespace {

constexpr int kFull = 65535;          // the keyboard's PWM: 0 is brightest, kFull is dark
constexpr int kLongestLine = 512;
constexpr int kHellosWithoutAnswer = 3;
constexpr int kRestarts = 3;
const QString kKey = QStringLiteral("display/brightness");

QString configFilePath()
{
    const QString overridePath = qEnvironmentVariable("KONSOLOS_CONFIG");
    if (!overridePath.isEmpty())
        return overridePath;
    QString base = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.config");
    return base + QStringLiteral("/konsolos/konsolos.conf");
}

// While this file is there konsolos-keyboard works on the keyboard through the same port.
QString busyFile()
{
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    return runtime.isEmpty() ? QString() : runtime + QStringLiteral("/konsolos-keyboard");
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed() : QByteArray();
}

// The number after `name`, or -1.
int valueAfter(const QByteArray &line, const QByteArray &name)
{
    const qsizetype at = line.lastIndexOf(name);
    if (at < 0)
        return -1;
    bool ok = false;
    const int value = line.mid(at + name.size()).trimmed().toInt(&ok);
    return ok && value >= 0 ? value : -1;
}

} // namespace

KeyboardLink::KeyboardLink(QObject *parent)
    : QObject(parent)
{
    m_search.setInterval(5000);
    connect(&m_search, &QTimer::timeout, this, &KeyboardLink::open);

    // Says hello until it is answered, a few times only: the keyboard as sold never reads.
    // Afterwards it keeps the volume keys ours; the keyboard takes them back after ten seconds.
    connect(&m_hello, &QTimer::timeout, this, [this] {
        if (!m_canSet && ++m_unanswered > kHellosWithoutAnswer) {
            m_hello.stop();
            return;
        }
        send("KONSOLOS 1");
    });

    m_save.setSingleShot(true);
    m_save.setInterval(1000);
    connect(&m_save, &QTimer::timeout, this, &KeyboardLink::remember);

    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (QDir(runtime).exists() && !runtime.isEmpty()) {
        auto *watcher = new QFileSystemWatcher({runtime}, this);
        connect(watcher, &QFileSystemWatcher::directoryChanged, this, &KeyboardLink::giveWay);
    }
    QTimer::singleShot(0, this, &KeyboardLink::open);
}

KeyboardLink::~KeyboardLink()
{
    if (m_save.isActive())
        remember();
    if (m_canSet)
        send("KONSOLOS 0");
    closePort();
}

QString KeyboardLink::findPort(const QString &sysTty)
{
    const QDir dir(sysTty);
    const QStringList names = dir.entryList({QStringLiteral("ttyACM*")}, QDir::Dirs | QDir::System);
    for (const QString &name : names) {
        // tty/ttyACM0/device is the USB interface; the names are one level above it.
        const QString usb = QDir(dir.filePath(name + QStringLiteral("/device"))).canonicalPath() + QStringLiteral("/../");
        if (readFile(usb + QStringLiteral("idVendor")) == "1209" && readFile(usb + QStringLiteral("idProduct")) == "0001"
            && readFile(usb + QStringLiteral("product")) == "My Custom Pico")
            return QStringLiteral("/dev/") + name;
    }
    return {};
}

void KeyboardLink::giveWay()
{
    if (!QFile::exists(busyFile())) {
        open();
    } else if (m_fd >= 0) {
        closePort();
        setCanSet(false);
        m_search.start();
    }
}

void KeyboardLink::open()
{
    if (m_fd >= 0 || QFile::exists(busyFile()))
        return;
    const QString given = qEnvironmentVariable("KONSOLOS_KEYBOARD_PORT");
    const QString path = given.isEmpty() ? findPort() : given;
    if (!path.isEmpty())
        m_fd = ::open(QFile::encodeName(path).constData(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (m_fd < 0) {
        m_search.start();
        return;
    }
    m_search.stop();

    // Raw: with echo on, the keyboard would get back everything it prints.
    termios tio{};
    if (::tcgetattr(m_fd, &tio) == 0) {
        ::cfmakeraw(&tio);
        ::tcsetattr(m_fd, TCSANOW, &tio);
    }
    m_buffer.clear();
    m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &KeyboardLink::readPort);

    m_unanswered = 0;
    m_promptSeen = false;
    m_hello.start(1000);
}

void KeyboardLink::closePort()
{
    m_hello.stop();
    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
        m_notifier = nullptr;
    }
    if (m_fd >= 0)
        ::close(m_fd);
    m_fd = -1;
}

void KeyboardLink::readPort()
{
    char data[1024];
    const ssize_t n = ::read(m_fd, data, sizeof data);
    if (n < 0 && (errno == EAGAIN || errno == EINTR))
        return;
    if (n <= 0) {
        closePort();
        setCanSet(false);
        m_search.start();
        return;
    }
    m_buffer.append(data, n);
    if (m_buffer.contains("REPL | ") || m_buffer.endsWith(">>> "))
        leaveSafeMode();
    qsizetype end;
    while ((end = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(end).trimmed();
        m_buffer.remove(0, end + 1);
        handleLine(line);
        if (m_fd < 0)
            return;
    }
    if (m_buffer.size() > kLongestLine)
        m_buffer.clear();
}

// The reset button on the back, pressed twice, puts the keyboard in CircuitPython's safe mode.
// There its program does not run: it stays on USB, at a Python prompt, and sends no keys.
void KeyboardLink::leaveSafeMode()
{
    if (m_promptSeen || m_restarts >= kRestarts)
        return;
    m_promptSeen = true;
    ++m_restarts;
    qWarning("keyboard: at its Python prompt; restarting it if it is in safe mode");
    // The first return ends the line our hellos were typed into. A keyboard whose program
    // was stopped by hand is not in safe mode, and stays at the prompt.
    send("\rimport microcontroller as m, supervisor as s; "
         "s.runtime.safe_mode_reason != s.SafeModeReason.NONE and "
         "(m.on_next_reset(m.RunMode.NORMAL), m.reset())\r");
}

// Lines can begin with the terminal's title, so names are looked for anywhere in them.
void KeyboardLink::handleLine(const QByteArray &line)
{
    const auto percentOf = [](int pwm) { return qRound((kFull - qMin(pwm, kFull)) * 100.0 / kFull); };

    if (const int pwm = valueAfter(line, "konsolos_link: "); pwm >= 0) {
        // The answer to a hello, or the keyboard has just started.
        const bool first = !m_canSet;
        m_unanswered = 0;
        m_restarts = 0;
        setCanSet(true);
        m_hello.start(4000);
        if (m_brightness < 0) {
            m_brightness = percentOf(pwm);
            emit brightnessChanged();
        }
        const int kept = QSettings(configFilePath(), QSettings::IniFormat).value(kKey, -1).toInt();
        if (first && kept >= 0)
            setBrightness(kept);
        return;
    }
    if (line.contains("konsolos_link screen key")) {
        emit screenKeyUsed();
        return;
    }
    if (line.contains("konsolos_link ready")) {
        setCanSet(false);
        m_unanswered = 0;
        m_hello.start(100);
        return;
    }
    if (const int pwm = valueAfter(line, "bl_pwm: "); pwm >= 0) {
        m_brightness = percentOf(pwm);
        emit brightnessChanged();
        emit brightnessKeyUsed();
        m_save.start();
    }
}

void KeyboardLink::setBrightness(int percent)
{
    if (!m_canSet)
        return;
    const int wanted = qBound(kDarkest, percent, 100);
    send("BL " + QByteArray::number(wanted));
    if (m_brightness == wanted)
        return;
    m_brightness = wanted;
    emit brightnessChanged();
    m_save.start();
}

void KeyboardLink::setBacklight(bool on)
{
    if (m_canSet)
        send(on ? "SCREEN 1" : "SCREEN 0");
}

void KeyboardLink::remember()
{
    m_save.stop();
    // Only a keyboard that can be told gets it back.
    if (!m_canSet)
        return;
    QSettings settings(configFilePath(), QSettings::IniFormat);
    settings.setValue(kKey, qMax(kDarkest, m_brightness));
}

void KeyboardLink::send(const QByteArray &line)
{
    // A full buffer means nobody reads; the next hello tries again.
    if (m_fd >= 0 && ::write(m_fd, (line + '\n').constData(), size_t(line.size() + 1)) < 0
        && errno != EAGAIN && errno != EINTR)
        qWarning("keyboard: cannot write: %s", strerror(errno));
}

void KeyboardLink::setCanSet(bool on)
{
    if (m_canSet == on)
        return;
    m_canSet = on;
    emit canSetChanged();
}
