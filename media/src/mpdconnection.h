// One connection to MPD over a Unix socket ("/path") or TCP ("host:port").
// Commands are queued and answered in order; each gets its pairs or an error.
#pragma once

#include "mpdprotocol.h"

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QQueue>
#include <QString>
#include <QIODevice>

#include <functional>

class MpdConnection : public QObject
{
    Q_OBJECT

public:
    // ok is false on ACK; then error holds MPD's message.
    using Callback = std::function<void(bool ok, const mpd::Pairs &pairs, const QString &error)>;

    explicit MpdConnection(QObject *parent = nullptr);
    ~MpdConnection() override;

    void open(const QString &endpoint);
    void close();
    bool isReady() const { return m_ready; }

    // Raw command bytes from mpd::command(); callback may be empty.
    void send(const QByteArray &cmd, Callback callback = {});
    int pendingCount() const { return int(m_queue.size()); }

signals:
    void ready();
    void closed(const QString &reason);

private:
    struct Pending {
        QByteArray cmd;
        Callback callback;
    };

    void onReadyRead();
    void writeNext();
    void fail(const QString &reason);

    QPointer<QIODevice> m_device;
    QByteArray m_buffer;
    QQueue<Pending> m_queue;
    bool m_ready = false;
    bool m_inFlight = false;
    bool m_greeted = false;
};
