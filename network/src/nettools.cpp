#include "nettools.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDnsLookup>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QRegularExpression>
#include <QStandardPaths>

namespace konsolosnet {

PingReply parsePingLine(const QString &line)
{
    PingReply reply;

    static const QRegularExpression seqRe(QStringLiteral("icmp_seq[= ](\\d+)"));
    static const QRegularExpression timeRe(
        QStringLiteral("time[=<]\\s*([0-9]+(?:[.,][0-9]+)?)\\s*ms"));

    const QRegularExpressionMatch seqMatch = seqRe.match(line);
    if (!seqMatch.hasMatch())
        return reply;

    reply.valid = true;
    reply.seq = seqMatch.captured(1).toInt();

    const QRegularExpressionMatch timeMatch = timeRe.match(line);
    if (timeMatch.hasMatch()) {
        QString value = timeMatch.captured(1);
        value.replace(QLatin1Char(','), QLatin1Char('.'));
        reply.timeMs = value.toDouble();
        reply.answered = true;
    } else {
        reply.timeout = true;
    }
    return reply;
}

QString processNameFromSs(const QString &field)
{
    static const QRegularExpression nameRe(QStringLiteral("\\(\"([^\"]+)\""));
    const QRegularExpressionMatch match = nameRe.match(field);
    if (match.hasMatch())
        return match.captured(1);

    QString text = field.trimmed();
    if (text.startsWith(QLatin1String("users:(")))
        text = text.mid(7);
    while (text.startsWith(QLatin1Char('(')) || text.startsWith(QLatin1Char('"')))
        text.remove(0, 1);
    while (text.endsWith(QLatin1Char(')')))
        text.chop(1);
    text = text.section(QLatin1Char(','), 0, 0);
    text.remove(QLatin1Char('"'));
    return text.trimmed();
}

PortRow parseSsLine(const QString &line, bool *ok)
{
    PortRow row;
    if (ok)
        *ok = false;

    const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")),
                                          Qt::SkipEmptyParts);
    if (parts.size() < 6)
        return row;

    row.proto = parts.at(0);
    row.local = parts.at(4);
    if (parts.size() >= 7)
        row.process = processNameFromSs(parts.mid(6).join(QLatin1Char(' ')));

    if (ok)
        *ok = true;
    return row;
}

double iperf3BitsPerSecond(const QByteArray &json, bool *ok)
{
    if (ok)
        *ok = false;

    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return 0.0;

    const QJsonObject end = doc.object().value(QStringLiteral("end")).toObject();
    double bits = end.value(QStringLiteral("sum_received")).toObject()
                     .value(QStringLiteral("bits_per_second")).toDouble(-1.0);
    if (bits < 0.0)
        bits = end.value(QStringLiteral("sum")).toObject()
                  .value(QStringLiteral("bits_per_second")).toDouble(-1.0);
    if (bits < 0.0)
        return 0.0;

    if (ok)
        *ok = true;
    return bits;
}

QString formatBitrate(double bitsPerSecond)
{
    if (bitsPerSecond >= 1.0e9)
        return QStringLiteral("%1 Gb/sn").arg(bitsPerSecond / 1.0e9, 0, 'f', 2);
    if (bitsPerSecond >= 1.0e6)
        return QCoreApplication::translate("NetTools", "%1 Mb/sn").arg(bitsPerSecond / 1.0e6, 0, 'f', 0);
    if (bitsPerSecond >= 1.0e3)
        return QStringLiteral("%1 kb/sn").arg(bitsPerSecond / 1.0e3, 0, 'f', 0);
    return QStringLiteral("%1 b/sn").arg(bitsPerSecond, 0, 'f', 0);
}

PingTool::PingTool(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyRead, this, &PingTool::readOutput);
    connect(&m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int exitCode, QProcess::ExitStatus status) {
        Q_UNUSED(exitCode)
        Q_UNUSED(status)
        if (!m_running)
            return;
        m_running = false;
        emit finished();
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || !m_running)
            return;
        m_running = false;
        emit finished();
    });
}

PingTool::~PingTool()
{
    if (m_process.state() != QProcess::NotRunning)
        m_process.kill();
}

QString PingTool::commandLine() const
{
    const QString target = m_host.isEmpty() ? QStringLiteral("<host>") : m_host;
    return QStringLiteral("ping -n -i 1 -W 2 %1").arg(target);
}

void PingTool::resetStats()
{
    m_samples.clear();
    m_sum = 0.0;
    m_min = 0.0;
    m_avg = 0.0;
    m_max = 0.0;
    m_sent = 0;
    m_received = 0;
    m_maxSeq = 0;
    m_buffer.clear();
}

void PingTool::start(const QString &host)
{
    stop();
    m_host = host;
    resetStats();
    m_running = true;
    emit statsChanged();

    m_process.start(QStringLiteral("ping"),
                    { QStringLiteral("-n"), QStringLiteral("-i"), QStringLiteral("1"),
                      QStringLiteral("-W"), QStringLiteral("2"), host });
}

void PingTool::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_process.kill();
    emit finished();
}

double PingTool::lossPercent() const
{
    if (m_sent <= 0)
        return 0.0;
    return (m_sent - m_received) * 100.0 / m_sent;
}

void PingTool::readOutput()
{
    m_buffer += QString::fromLocal8Bit(m_process.readAll());
    int index = -1;
    while ((index = m_buffer.indexOf(QLatin1Char('\n'))) >= 0) {
        const QString line = m_buffer.left(index).trimmed();
        m_buffer.remove(0, index + 1);
        if (!line.isEmpty())
            handleLine(line);
    }
}

void PingTool::handleLine(const QString &line)
{
    emit lineReceived(line);

    const PingReply reply = parsePingLine(line);
    if (!reply.valid)
        return;

    if (reply.seq > m_maxSeq) {
        m_sent += reply.seq - m_maxSeq;
        m_maxSeq = reply.seq;
    }

    if (reply.answered) {
        ++m_received;
        m_samples.append(reply.timeMs);
        while (m_samples.size() > 60)
            m_samples.removeFirst();

        m_sum += reply.timeMs;
        if (m_received == 1) {
            m_min = reply.timeMs;
            m_max = reply.timeMs;
        } else {
            m_min = qMin(m_min, reply.timeMs);
            m_max = qMax(m_max, reply.timeMs);
        }
        m_avg = m_sum / m_received;
    }

    emit statsChanged();
}

DnsTool::DnsTool(QObject *parent)
    : QObject(parent)
{
}

DnsTool::~DnsTool()
{
    stop();
}

QString DnsTool::commandLine() const
{
    const QString target = m_host.isEmpty() ? QStringLiteral("<host>") : m_host;
    return QStringLiteral("dig +short %1").arg(target);
}

void DnsTool::start(const QString &host)
{
    stop();
    m_host = host;
    m_results.clear();
    m_elapsed = 0;
    m_pending = 2;
    m_clock.start();

    auto *a = new QDnsLookup(QDnsLookup::A, host, this);
    connect(a, &QDnsLookup::finished, this, [this, a] { handleLookup(a, QStringLiteral("A")); });
    m_lookups.append(a);
    a->lookup();

    auto *aaaa = new QDnsLookup(QDnsLookup::AAAA, host, this);
    connect(aaaa, &QDnsLookup::finished, this, [this, aaaa] {
        handleLookup(aaaa, QStringLiteral("AAAA"));
    });
    m_lookups.append(aaaa);
    aaaa->lookup();
}

void DnsTool::stop()
{
    m_pending = 0;
    const QList<QDnsLookup *> lookups = m_lookups;
    m_lookups.clear();
    for (QDnsLookup *lookup : lookups) {
        disconnect(lookup, nullptr, this, nullptr);
        lookup->abort();
        lookup->deleteLater();
    }
}

void DnsTool::handleLookup(QDnsLookup *lookup, const QString &type)
{
    if (!lookup)
        return;

    if (m_lookups.contains(lookup))
        m_lookups.removeAll(lookup);
    lookup->deleteLater();

    if (lookup->error() == QDnsLookup::NoError) {
        const auto records = lookup->hostAddressRecords();
        if (records.isEmpty()) {
            const QString line = QStringLiteral("%1  %2").arg(type, tr("kayıt yok"));
            m_results.append(line);
            emit lineReceived(line);
        } else {
            for (const QDnsHostAddressRecord &record : records) {
                const QString line = QStringLiteral("%1  %2").arg(type, record.value().toString());
                m_results.append(line);
                emit lineReceived(line);
            }
        }
    } else {
        const QString line = QStringLiteral("%1  %2").arg(type, lookup->errorString());
        m_results.append(line);
        emit lineReceived(line);
    }

    if (m_pending > 0)
        --m_pending;
    if (m_pending == 0) {
        m_elapsed = int(m_clock.elapsed());
        emit finished();
    }
}

TraceTool::TraceTool(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyRead, this, &TraceTool::readOutput);
    connect(&m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int exitCode, QProcess::ExitStatus status) {
        Q_UNUSED(exitCode)
        Q_UNUSED(status)
        readOutput();
        if (!m_running)
            return;
        m_running = false;
        emit finished();
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || !m_running)
            return;
        m_running = false;
        emit finished();
    });
}

TraceTool::~TraceTool()
{
    if (m_process.state() != QProcess::NotRunning)
        m_process.kill();
}

QString TraceTool::commandLine() const
{
    const QString target = m_host.isEmpty() ? QStringLiteral("<host>") : m_host;
    return QStringLiteral("tracepath -n %1").arg(target);
}

void TraceTool::start(const QString &host)
{
    stop();
    m_host = host;
    m_lines.clear();
    m_buffer.clear();

    m_available = !QStandardPaths::findExecutable(QStringLiteral("tracepath")).isEmpty();
    if (!m_available) {
        emit unavailable(tr("tracepath kurulu değil (iputils-tracepath)"));
        emit finished();
        return;
    }

    m_running = true;
    m_process.start(QStringLiteral("tracepath"), { QStringLiteral("-n"), host });
}

void TraceTool::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_process.kill();
    emit finished();
}

void TraceTool::readOutput()
{
    m_buffer += QString::fromLocal8Bit(m_process.readAll());
    int index = -1;
    while ((index = m_buffer.indexOf(QLatin1Char('\n'))) >= 0) {
        const QString line = m_buffer.left(index).trimmed();
        m_buffer.remove(0, index + 1);
        if (line.isEmpty())
            continue;
        m_lines.append(line);
        emit lineReceived(line);
    }
}

SpeedTool::SpeedTool(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyRead, this, [this] { m_output += m_process.readAll(); });
    connect(&m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int exitCode, QProcess::ExitStatus status) {
        Q_UNUSED(exitCode)
        Q_UNUSED(status)
        m_output += m_process.readAll();
        m_running = false;

        bool ok = false;
        const double bits = iperf3BitsPerSecond(m_output, &ok);
        m_hasResult = ok;
        m_bitsPerSecond = bits;
        if (ok)
            emit finished(true, resultText());
        else
            emit finished(false, tr("iperf3 çıktısı okunamadı"));
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || !m_running)
            return;
        m_running = false;
        emit finished(false, tr("iperf3 kurulu değil"));
    });
}

SpeedTool::~SpeedTool()
{
    if (m_process.state() != QProcess::NotRunning)
        m_process.kill();
}

QString SpeedTool::commandLine() const
{
    const QString target = m_server.isEmpty() ? QStringLiteral("<sunucu>") : m_server;
    return QStringLiteral("iperf3 -c %1 -J").arg(target);
}

QString SpeedTool::resultText() const
{
    if (!m_hasResult)
        return QString();
    return formatBitrate(m_bitsPerSecond);
}

void SpeedTool::start(const QString &server)
{
    stop();
    m_server = server;
    m_output.clear();
    m_bitsPerSecond = 0.0;
    m_hasResult = false;

    m_available = !QStandardPaths::findExecutable(QStringLiteral("iperf3")).isEmpty();
    if (!m_available) {
        emit unavailable(tr("iperf3 kurulu değil"));
        emit finished(false, tr("iperf3 kurulu değil"));
        return;
    }

    m_running = true;
    m_process.start(QStringLiteral("iperf3"),
                    { QStringLiteral("-c"), server, QStringLiteral("-J") });
}

void SpeedTool::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_process.kill();
    emit finished(false, tr("Hız testi durduruldu"));
}

PortsTool::PortsTool(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyRead, this, [this] { m_output += m_process.readAll(); });
    connect(&m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int exitCode, QProcess::ExitStatus status) {
        Q_UNUSED(exitCode)
        Q_UNUSED(status)
        m_output += m_process.readAll();
        m_running = false;

        m_rows.clear();
        const QList<QByteArray> lines = m_output.split('\n');
        for (const QByteArray &raw : lines) {
            const QString line = QString::fromLocal8Bit(raw).trimmed();
            if (line.isEmpty())
                continue;
            bool ok = false;
            const PortRow row = parseSsLine(line, &ok);
            if (ok)
                m_rows.append(row);
        }
        emit rowsChanged();
        emit finished(true, tr("%1 bağlantı").arg(m_rows.size()));
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || !m_running)
            return;
        m_running = false;
        emit finished(false, tr("ss kurulu değil"));
    });
}

PortsTool::~PortsTool()
{
    if (m_process.state() != QProcess::NotRunning)
        m_process.kill();
}

QString PortsTool::commandLine() const
{
    return QStringLiteral("ss -tulpnH");
}

void PortsTool::start()
{
    stop();
    m_output.clear();
    m_rows.clear();

    m_available = !QStandardPaths::findExecutable(QStringLiteral("ss")).isEmpty();
    if (!m_available) {
        emit finished(false, tr("ss kurulu değil"));
        return;
    }

    m_running = true;
    m_process.start(QStringLiteral("ss"), { QStringLiteral("-tulpnH") });
}

void PortsTool::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_process.kill();
    emit finished(false, tr("Tarama durduruldu"));
}

} // namespace konsolosnet
