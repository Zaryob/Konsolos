#pragma once

#include <QList>
#include <QObject>
#include <QQueue>
#include <QString>

#include "sshconfigfile.h"

class QTimer;

// Tries a short TCP connection to the servers' ports; skipped with a ProxyJump.
class Reachability : public QObject
{
    Q_OBJECT

public:
    struct Target
    {
        QString alias;
        QString host;
        int port = 22;
        bool skip = false;
    };

    explicit Reachability(QObject *parent = nullptr);

    void setTargets(const QList<Target> &targets);
    void setEntries(const QList<SshEntry> &entries);
    QList<Target> targets() const;

    void probe(const QString &alias, const QString &host, int port, bool skip = false);
    void probeAll();

    void start(int intervalMs = 30000);
    void stop();
    bool isRunning() const;

signals:
    void result(const QString &alias, const QString &state, int latencyMs);

private:
    void pump();

    QList<Target> m_targets;
    QQueue<Target> m_pending;
    QTimer *m_timer = nullptr;
    int m_active = 0;
};
