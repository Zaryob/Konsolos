#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

class QDnsLookup;

namespace konsolosnet {

struct PingReply {
    bool valid = false;
    int seq = -1;
    double timeMs = -1.0;
    bool answered = false;
    bool timeout = false;
};

PingReply parsePingLine(const QString &line);

struct PortRow {
    QString proto;
    QString local;
    QString process;
};

PortRow parseSsLine(const QString &line, bool *ok = nullptr);
QString processNameFromSs(const QString &field);

double iperf3BitsPerSecond(const QByteArray &json, bool *ok = nullptr);
QString formatBitrate(double bitsPerSecond);

class PingTool : public QObject
{
    Q_OBJECT

public:
    explicit PingTool(QObject *parent = nullptr);
    ~PingTool() override;

    void start(const QString &host);
    void stop();

    bool running() const { return m_running; }
    QString host() const { return m_host; }
    QString commandLine() const;
    QList<double> samples() const { return m_samples; }
    double minMs() const { return m_min; }
    double avgMs() const { return m_avg; }
    double maxMs() const { return m_max; }
    double lossPercent() const;
    int sent() const { return m_sent; }
    int received() const { return m_received; }

signals:
    void lineReceived(const QString &line);
    void statsChanged();
    void finished();

private:
    void readOutput();
    void handleLine(const QString &line);
    void resetStats();

    QProcess m_process;
    QString m_host;
    QString m_buffer;
    QList<double> m_samples;
    double m_sum = 0.0;
    double m_min = 0.0;
    double m_avg = 0.0;
    double m_max = 0.0;
    int m_sent = 0;
    int m_received = 0;
    int m_maxSeq = 0;
    bool m_running = false;
};

class DnsTool : public QObject
{
    Q_OBJECT

public:
    explicit DnsTool(QObject *parent = nullptr);
    ~DnsTool() override;

    void start(const QString &host);
    void stop();

    QString host() const { return m_host; }
    QString commandLine() const;
    QStringList results() const { return m_results; }
    int elapsedMs() const { return m_elapsed; }

signals:
    void lineReceived(const QString &line);
    void finished();

private:
    void handleLookup(QDnsLookup *lookup, const QString &type);

    QList<QDnsLookup *> m_lookups;
    QStringList m_results;
    QElapsedTimer m_clock;
    QString m_host;
    int m_elapsed = 0;
    int m_pending = 0;
};

class TraceTool : public QObject
{
    Q_OBJECT

public:
    explicit TraceTool(QObject *parent = nullptr);
    ~TraceTool() override;

    void start(const QString &host);
    void stop();

    bool available() const { return m_available; }
    bool running() const { return m_running; }
    QString host() const { return m_host; }
    QString commandLine() const;
    QStringList lines() const { return m_lines; }

signals:
    void lineReceived(const QString &line);
    void unavailable(const QString &message);
    void finished();

private:
    void readOutput();

    QProcess m_process;
    QStringList m_lines;
    QString m_host;
    QString m_buffer;
    bool m_available = true;
    bool m_running = false;
};

class SpeedTool : public QObject
{
    Q_OBJECT

public:
    explicit SpeedTool(QObject *parent = nullptr);
    ~SpeedTool() override;

    void start(const QString &server);
    void stop();

    bool available() const { return m_available; }
    bool running() const { return m_running; }
    bool hasResult() const { return m_hasResult; }
    double bitsPerSecond() const { return m_bitsPerSecond; }
    QString resultText() const;
    QString commandLine() const;

signals:
    void unavailable(const QString &message);
    void finished(bool ok, const QString &message);

private:
    QProcess m_process;
    QByteArray m_output;
    QString m_server;
    double m_bitsPerSecond = 0.0;
    bool m_available = true;
    bool m_running = false;
    bool m_hasResult = false;
};

class PortsTool : public QObject
{
    Q_OBJECT

public:
    explicit PortsTool(QObject *parent = nullptr);
    ~PortsTool() override;

    void start();
    void stop();

    bool available() const { return m_available; }
    bool running() const { return m_running; }
    QString commandLine() const;
    QList<PortRow> rows() const { return m_rows; }

signals:
    void rowsChanged();
    void finished(bool ok, const QString &message);

private:
    QProcess m_process;
    QByteArray m_output;
    QList<PortRow> m_rows;
    bool m_available = true;
    bool m_running = false;
};

} // namespace konsolosnet
