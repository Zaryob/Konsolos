#include "pinboard.h"

#include "pinheader.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {
constexpr char kConsumer[] = "konsolos-pins";
constexpr int kHeaderGpios = 28;   // GPIO0..27 are on the header
}

PinBoard::PinBoard(QObject *parent)
    : QObject(parent)
{
    m_clock.start();
    m_tick.setInterval(100);
    connect(&m_tick, &QTimer::timeout, this, &PinBoard::traceChanged);
    openChip();
    refresh();
}

PinBoard::~PinBoard()
{
    releaseAll();
    if (m_chipFd >= 0)
        ::close(m_chipFd);
}

bool PinBoard::openChip()
{
    const QDir dir(m_devDir);
    int fallback = -1;
    QString fallbackName;
    for (const QString &name : dir.entryList({QStringLiteral("gpiochip*")}, QDir::System | QDir::Files, QDir::Name)) {
        const int fd = ::open(QFile::encodeName(dir.filePath(name)).constData(), O_RDWR | O_CLOEXEC);
        if (fd < 0)
            continue;
        gpiochip_info info{};
        if (::ioctl(fd, GPIO_GET_CHIPINFO_IOCTL, &info) < 0) {
            ::close(fd);
            continue;
        }
        const QString label = QString::fromLatin1(info.label);
        if (label == QLatin1String("pinctrl-rp1")) {
            if (fallback >= 0)
                ::close(fallback);
            m_chipFd = fd;
            m_chipName = name + QStringLiteral(" · RP1");
            return true;
        }
        // Older Pis: the first chip with enough lines is the header bank.
        if (fallback < 0 && info.lines >= kHeaderGpios) {
            fallback = fd;
            fallbackName = name + QStringLiteral(" · ") + label;
        } else {
            ::close(fd);
        }
    }
    if (fallback >= 0) {
        m_chipFd = fallback;
        m_chipName = fallbackName;
        return true;
    }
    return false;
}

void PinBoard::setError(const QString &e)
{
    if (m_lastError == e)
        return;
    m_lastError = e;
    emit lastErrorChanged();
}

void PinBoard::refresh()
{
    QHash<int, pins::PinctrlLine> ctl;
    if (!QStandardPaths::findExecutable(QStringLiteral("pinctrl")).isEmpty()) {
        QProcess p;
        p.start(QStringLiteral("pinctrl"), {QStringLiteral("get")});
        if (p.waitForFinished(2000))
            ctl = pins::parsePinctrl(QString::fromLocal8Bit(p.readAllStandardOutput()));
    }

    m_info.clear();
    for (int gpio = 0; gpio < kHeaderGpios; ++gpio) {
        QVariantMap m;
        if (m_chipFd >= 0) {
            gpio_v2_line_info info{};
            info.offset = quint32(gpio);
            if (::ioctl(m_chipFd, GPIO_V2_GET_LINEINFO_IOCTL, &info) == 0) {
                m.insert(QStringLiteral("used"), (info.flags & GPIO_V2_LINE_FLAG_USED) != 0);
                m.insert(QStringLiteral("output"), (info.flags & GPIO_V2_LINE_FLAG_OUTPUT) != 0);
                m.insert(QStringLiteral("consumer"), QString::fromLatin1(info.consumer));
            }
        }
        if (ctl.contains(gpio)) {
            const auto &c = ctl.value(gpio);
            m.insert(QStringLiteral("func"), c.func);
            m.insert(QStringLiteral("funcName"), c.name);
            m.insert(QStringLiteral("high"), c.high);
            m.insert(QStringLiteral("pull"), c.pull);
        }
        m_info.insert(gpio, m);
    }
    // Watched lines know their level better than pinctrl.
    for (auto it = m_lines.begin(); it != m_lines.end(); ++it) {
        bool high = false;
        if (readValue(it.key(), &high))
            it->value = high;
    }
    emit changed();
    emit selectionChanged();
}

bool PinBoard::isLocked(int gpio) const
{
    if (gpio < 0 || gpio >= kHeaderGpios || pins::reservedByDevice(gpio))
        return true;
    const QVariantMap m = m_info.value(gpio);
    if (pins::isAltFunction(m.value(QStringLiteral("func")).toString()))
        return true;
    // Claimed by someone else (a driver or another program).
    const QString consumer = m.value(QStringLiteral("consumer")).toString();
    return m.value(QStringLiteral("used")).toBool() && consumer != QLatin1String(kConsumer)
           && !m_lines.contains(gpio);
}

QVariantList PinBoard::pins() const
{
    QVariantList out;
    for (const pins::HeaderPin &p : pins::header()) {
        QVariantMap m;
        m.insert(QStringLiteral("physical"), p.physical);
        m.insert(QStringLiteral("gpio"), p.gpio);
        m.insert(QStringLiteral("alt"), QString::fromLatin1(p.alt));
        switch (p.kind) {
        case pins::Kind::Gpio: m.insert(QStringLiteral("kind"), QStringLiteral("gpio")); break;
        case pins::Kind::Power3v3: m.insert(QStringLiteral("kind"), QStringLiteral("3v3")); break;
        case pins::Kind::Power5v: m.insert(QStringLiteral("kind"), QStringLiteral("5v")); break;
        case pins::Kind::Ground: m.insert(QStringLiteral("kind"), QStringLiteral("gnd")); break;
        }
        if (p.gpio >= 0) {
            const QVariantMap info = m_info.value(p.gpio);
            const auto line = m_lines.constFind(p.gpio);
            const bool watched = line != m_lines.constEnd();
            m.insert(QStringLiteral("locked"), isLocked(p.gpio));
            m.insert(QStringLiteral("watched"), watched);
            m.insert(QStringLiteral("output"), watched ? line->output : info.value(QStringLiteral("output")).toBool());
            m.insert(QStringLiteral("high"), watched ? line->value : info.value(QStringLiteral("high")).toBool());
            m.insert(QStringLiteral("funcName"), info.value(QStringLiteral("funcName")));
            m.insert(QStringLiteral("edges"), watched ? line->edges : 0);
        }
        out.append(m);
    }
    return out;
}

void PinBoard::setSelectedGpio(int gpio)
{
    if (m_selected == gpio)
        return;
    m_selected = gpio;
    emit selectionChanged();
    emit traceChanged();
}

QVariantMap PinBoard::selected() const
{
    QVariantMap m;
    m.insert(QStringLiteral("gpio"), m_selected);
    m.insert(QStringLiteral("physical"), pins::physicalFor(m_selected));
    m.insert(QStringLiteral("locked"), isLocked(m_selected));
    const QVariantMap info = m_info.value(m_selected);
    const auto line = m_lines.constFind(m_selected);
    const bool watched = line != m_lines.constEnd();
    m.insert(QStringLiteral("watched"), watched);
    m.insert(QStringLiteral("output"), watched ? line->output : info.value(QStringLiteral("output")).toBool());
    m.insert(QStringLiteral("high"), watched ? line->value : info.value(QStringLiteral("high")).toBool());
    m.insert(QStringLiteral("bias"), watched ? line->bias : QString());
    m.insert(QStringLiteral("edges"), watched ? line->edges : 0);
    m.insert(QStringLiteral("funcName"), info.value(QStringLiteral("funcName")));
    m.insert(QStringLiteral("consumer"), info.value(QStringLiteral("consumer")));
    return m;
}

QVariantList PinBoard::trace() const
{
    // Points over the last kTraceMs: x in 0..1 (old → new), level 0/1.
    QVariantList out;
    const auto line = m_lines.constFind(m_selected);
    if (line == m_lines.constEnd())
        return out;
    const qint64 now = m_clock.elapsed();
    const qint64 start = now - kTraceMs;
    bool level = line->value;
    // Level at the start of the window: the last record before it, or the
    // first record (the level when watching started).
    bool startLevel = line->history.isEmpty() ? level : line->history.first().second;
    for (const auto &h : line->history) {
        if (h.first <= start)
            startLevel = h.second;
    }
    out << QVariantMap{{QStringLiteral("x"), 0.0}, {QStringLiteral("v"), startLevel ? 1 : 0}};
    for (const auto &h : line->history) {
        if (h.first <= start)
            continue;
        out << QVariantMap{{QStringLiteral("x"), double(h.first - start) / kTraceMs},
                           {QStringLiteral("v"), h.second ? 1 : 0}};
    }
    out << QVariantMap{{QStringLiteral("x"), 1.0}, {QStringLiteral("v"), level ? 1 : 0}};
    return out;
}

void PinBoard::setActive(bool on)
{
    if (m_active == on)
        return;
    m_active = on;
    if (on) {
        refresh();
    } else {
        // Leaving the panel gives every pin back as an input.
        releaseAll();
        m_tick.stop();
    }
    emit activeChanged();
}

bool PinBoard::request(int gpio, bool output, const QString &bias, bool initialHigh)
{
    if (m_chipFd < 0) {
        setError(tr("GPIO çipi açılamadı"));
        return false;
    }
    gpio_v2_line_request req{};
    req.offsets[0] = quint32(gpio);
    req.num_lines = 1;
    std::strncpy(req.consumer, kConsumer, sizeof req.consumer - 1);
    quint64 flags = output ? GPIO_V2_LINE_FLAG_OUTPUT
                           : (GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_EDGE_RISING | GPIO_V2_LINE_FLAG_EDGE_FALLING);
    if (bias == QLatin1String("up"))
        flags |= GPIO_V2_LINE_FLAG_BIAS_PULL_UP;
    else if (bias == QLatin1String("down"))
        flags |= GPIO_V2_LINE_FLAG_BIAS_PULL_DOWN;
    else
        flags |= GPIO_V2_LINE_FLAG_BIAS_DISABLED;
    req.config.flags = flags;
    if (output) {
        req.config.num_attrs = 1;
        req.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
        req.config.attrs[0].attr.values = initialHigh ? 1 : 0;
        req.config.attrs[0].mask = 1;
    }
    req.event_buffer_size = 64;
    if (::ioctl(m_chipFd, GPIO_V2_GET_LINE_IOCTL, &req) < 0) {
        setError(tr("GPIO%1 alınamadı: %2").arg(gpio).arg(QString::fromLocal8Bit(std::strerror(errno))));
        return false;
    }
    Line l;
    l.fd = req.fd;
    l.output = output;
    l.bias = bias;
    l.value = initialHigh;
    if (!output) {
        l.notifier = new QSocketNotifier(req.fd, QSocketNotifier::Read, this);
        connect(l.notifier, &QSocketNotifier::activated, this, [this, gpio] { readEvents(gpio); });
    }
    m_lines.insert(gpio, l);
    bool high = false;
    if (readValue(gpio, &high))
        m_lines[gpio].value = high;
    m_lines[gpio].history.append({m_clock.elapsed(), m_lines[gpio].value});
    if (!m_tick.isActive())
        m_tick.start();
    setError(QString());
    return true;
}

void PinBoard::release(int gpio)
{
    auto it = m_lines.find(gpio);
    if (it == m_lines.end())
        return;
    if (it->output) {
        // Back to an input before letting go, so nothing stays driven.
        gpio_v2_line_config cfg{};
        cfg.flags = GPIO_V2_LINE_FLAG_INPUT;
        ::ioctl(it->fd, GPIO_V2_LINE_SET_CONFIG_IOCTL, &cfg);
    }
    delete it->notifier;
    ::close(it->fd);
    m_lines.erase(it);
    if (m_lines.isEmpty())
        m_tick.stop();
}

void PinBoard::releaseAll()
{
    const QList<int> keys = m_lines.keys();
    for (int g : keys)
        release(g);
    if (!keys.isEmpty()) {
        emit changed();
        emit selectionChanged();
    }
}

bool PinBoard::readValue(int gpio, bool *high) const
{
    const auto it = m_lines.constFind(gpio);
    if (it == m_lines.constEnd())
        return false;
    gpio_v2_line_values v{};
    v.mask = 1;
    if (::ioctl(it->fd, GPIO_V2_LINE_GET_VALUES_IOCTL, &v) < 0)
        return false;
    *high = (v.bits & 1) != 0;
    return true;
}

void PinBoard::readEvents(int gpio)
{
    auto it = m_lines.find(gpio);
    if (it == m_lines.end())
        return;
    gpio_v2_line_event ev[16];
    const ssize_t n = ::read(it->fd, ev, sizeof ev);
    if (n <= 0)
        return;
    const qint64 base = m_clock.msecsSinceReference();
    for (int i = 0; i < int(n / ssize_t(sizeof ev[0])); ++i) {
        const bool high = ev[i].id == GPIO_V2_LINE_EVENT_RISING_EDGE;
        it->value = high;
        ++it->edges;
        it->history.append({qint64(ev[i].timestamp_ns / 1000000) - base, high});
    }
    // Keep a little more than the window.
    const qint64 cutoff = m_clock.elapsed() - kTraceMs - 500;
    while (it->history.size() > 2 && it->history.at(1).first < cutoff)
        it->history.removeFirst();
    emit changed();
    if (gpio == m_selected) {
        emit selectionChanged();
        emit traceChanged();
    }
}

bool PinBoard::watch(int gpio, bool on)
{
    if (!on) {
        release(gpio);
        emit changed();
        emit selectionChanged();
        return true;
    }
    if (isLocked(gpio)) {
        setError(tr("GPIO%1 cihazın kullanımında").arg(gpio));
        return false;
    }
    if (m_lines.contains(gpio))
        return true;
    const bool ok = request(gpio, false, QStringLiteral("none"), false);
    emit changed();
    emit selectionChanged();
    return ok;
}

bool PinBoard::setOutput(int gpio, bool output)
{
    if (isLocked(gpio)) {
        setError(tr("GPIO%1 cihazın kullanımında").arg(gpio));
        return false;
    }
    const QString bias = m_lines.contains(gpio) ? m_lines.value(gpio).bias : QStringLiteral("none");
    release(gpio);
    // An output always starts low.
    const bool ok = request(gpio, output, output ? QStringLiteral("none") : bias, false);
    emit changed();
    emit selectionChanged();
    return ok;
}

bool PinBoard::setValue(int gpio, bool high)
{
    auto it = m_lines.find(gpio);
    if (it == m_lines.end() || !it->output)
        return false;
    gpio_v2_line_values v{};
    v.mask = 1;
    v.bits = high ? 1 : 0;
    if (::ioctl(it->fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &v) < 0)
        return false;
    it->value = high;
    it->history.append({m_clock.elapsed(), high});
    emit changed();
    emit selectionChanged();
    emit traceChanged();
    return true;
}

bool PinBoard::setBias(int gpio, const QString &bias)
{
    auto it = m_lines.find(gpio);
    if (it == m_lines.end() || it->output)
        return false;
    release(gpio);
    const bool ok = request(gpio, false, bias, false);
    emit changed();
    emit selectionChanged();
    return ok;
}
