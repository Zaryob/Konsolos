#include "reachability.h"

#include <QElapsedTimer>
#include <QTcpSocket>
#include <QTimer>

#include <algorithm>
#include <functional>

namespace {

constexpr int kTimeoutMs = 1000;
constexpr int kMaxParallel = 4;

class ProbeRunner : public QObject
{
public:
    ProbeRunner(const QString &alias, const QString &host, int port, QObject *parent)
        : QObject(parent)
        , m_alias(alias)
    {
        m_clock.start();

        m_socket = new QTcpSocket(this);
        m_timer = new QTimer(this);
        m_timer->setSingleShot(true);
        m_timer->setInterval(kTimeoutMs);

        connect(m_timer, &QTimer::timeout, this, [this] { finish(false); });
        connect(m_socket, &QTcpSocket::connected, this, [this] { finish(true); });
        connect(m_socket, &QAbstractSocket::errorOccurred, this,
                [this](QAbstractSocket::SocketError) { finish(false); });

        m_socket->connectToHost(host, static_cast<quint16>(port));
        m_timer->start();
    }

    void finish(bool up)
    {
        if (m_done) {
            return;
        }
        m_done = true;
        m_timer->stop();
        m_socket->abort();

        const int latency = up ? static_cast<int>(m_clock.elapsed()) : -1;
        const QString state = up ? QStringLiteral("up") : QStringLiteral("down");
        if (m_onDone) {
            m_onDone(m_alias, state, latency);
        }
        deleteLater();
    }

    std::function<void(const QString &, const QString &, int)> m_onDone;

private:
    QString m_alias;
    QTcpSocket *m_socket = nullptr;
    QTimer *m_timer = nullptr;
    QElapsedTimer m_clock;
    bool m_done = false;
};

} // namespace

Reachability::Reachability(QObject *parent)
    : QObject(parent)
{
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &Reachability::probeAll);
}

void Reachability::setTargets(const QList<Target> &targets)
{
    m_targets = targets;
}

void Reachability::setEntries(const QList<SshEntry> &entries)
{
    m_targets.clear();
    for (const SshEntry &entry : entries) {
        if (entry.alias.isEmpty()) {
            continue;
        }
        Target target;
        target.alias = entry.alias;
        target.host = entry.hostName.isEmpty() ? entry.alias : entry.hostName;
        target.port = entry.port > 0 ? entry.port : 22;
        target.skip = !entry.proxyJump.isEmpty();
        m_targets.append(target);
    }
}

QList<Reachability::Target> Reachability::targets() const
{
    return m_targets;
}

void Reachability::probe(const QString &alias, const QString &host, int port, bool skip)
{
    if (skip) {
        emit result(alias, QStringLiteral("skipped"), -1);
        return;
    }

    Target target;
    target.alias = alias;
    target.host = host;
    target.port = port > 0 ? port : 22;
    m_pending.enqueue(target);
    pump();
}

void Reachability::probeAll()
{
    for (const Target &target : m_targets) {
        if (target.skip) {
            emit result(target.alias, QStringLiteral("skipped"), -1);
            continue;
        }
        m_pending.enqueue(target);
    }
    pump();
}

void Reachability::pump()
{
    while (m_active < kMaxParallel && !m_pending.isEmpty()) {
        const Target target = m_pending.dequeue();
        ++m_active;

        auto *runner = new ProbeRunner(target.alias, target.host, target.port, this);
        runner->m_onDone = [this](const QString &alias, const QString &state, int latency) {
            m_active = qMax(0, m_active - 1);
            emit result(alias, state, latency);
            pump();
        };
    }
}

void Reachability::start(int intervalMs)
{
    m_timer->start(intervalMs > 0 ? intervalMs : 30000);
    probeAll();
}

void Reachability::stop()
{
    m_timer->stop();
}

bool Reachability::isRunning() const
{
    return m_timer->isActive();
}
