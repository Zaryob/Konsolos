#include "mpdconnection.h"

#include <QLocalSocket>
#include <QTcpSocket>

MpdConnection::MpdConnection(QObject *parent)
    : QObject(parent)
{
}

MpdConnection::~MpdConnection()
{
    close();
}

void MpdConnection::open(const QString &endpoint)
{
    close();
    m_greeted = false;
    m_ready = false;
    m_inFlight = false;
    m_buffer.clear();

    if (endpoint.startsWith(QLatin1Char('/'))) {
        auto *s = new QLocalSocket(this);
        m_device = s;
        connect(s, &QLocalSocket::readyRead, this, &MpdConnection::onReadyRead);
        connect(s, &QLocalSocket::disconnected, this, [this] { fail(QStringLiteral("disconnected")); });
        connect(s, &QLocalSocket::errorOccurred, this, [this, s] { fail(s->errorString()); });
        s->connectToServer(endpoint);
    } else {
        const int colon = endpoint.lastIndexOf(QLatin1Char(':'));
        const QString host = colon > 0 ? endpoint.left(colon) : endpoint;
        const quint16 port = colon > 0 ? quint16(endpoint.mid(colon + 1).toUInt()) : 6600;
        auto *s = new QTcpSocket(this);
        m_device = s;
        connect(s, &QTcpSocket::readyRead, this, &MpdConnection::onReadyRead);
        connect(s, &QTcpSocket::disconnected, this, [this] { fail(QStringLiteral("disconnected")); });
        connect(s, &QTcpSocket::errorOccurred, this, [this, s] { fail(s->errorString()); });
        s->connectToHost(host, port);
    }
}

void MpdConnection::close()
{
    if (m_device) {
        QIODevice *d = m_device;
        m_device = nullptr;
        d->disconnect(this);
        if (auto *l = qobject_cast<QLocalSocket *>(d))
            l->abort();
        else if (auto *t = qobject_cast<QTcpSocket *>(d))
            t->abort();
        d->deleteLater();
    }
    m_ready = false;
    m_inFlight = false;
    // Callbacks of dropped commands are not called: their owner reconnects.
    m_queue.clear();
}

void MpdConnection::fail(const QString &reason)
{
    if (!m_device)
        return;
    close();
    emit closed(reason);
}

void MpdConnection::send(const QByteArray &cmd, Callback callback)
{
    m_queue.enqueue({cmd, std::move(callback)});
    if (m_ready && !m_inFlight)
        writeNext();
}

void MpdConnection::writeNext()
{
    if (!m_device || m_queue.isEmpty())
        return;
    m_inFlight = true;
    m_device->write(m_queue.head().cmd);
}

void MpdConnection::onReadyRead()
{
    if (!m_device)
        return;
    m_buffer += m_device->readAll();

    if (!m_greeted) {
        const int nl = m_buffer.indexOf('\n');
        if (nl < 0)
            return;
        const QByteArray greeting = m_buffer.left(nl);
        m_buffer.remove(0, nl + 1);
        if (!greeting.startsWith("OK MPD")) {
            fail(QStringLiteral("not an MPD server"));
            return;
        }
        m_greeted = true;
        m_ready = true;
        emit ready();
        if (!m_inFlight)
            writeNext();
    }

    // A response ends with a line "OK" or "ACK ...".
    while (m_inFlight && !m_queue.isEmpty()) {
        int start = 0;
        int end = -1;
        bool ok = true;
        QByteArray ackLine;
        while (true) {
            const int nl = m_buffer.indexOf('\n', start);
            if (nl < 0)
                return;   // wait for more
            const QByteArray line = m_buffer.mid(start, nl - start);
            if (line == "OK") {
                end = nl;
                break;
            }
            if (line.startsWith("ACK ")) {
                ok = false;
                ackLine = line;
                end = nl;
                break;
            }
            start = nl + 1;
        }
        const QByteArray body = m_buffer.left(start);
        m_buffer.remove(0, end + 1);
        Pending p = m_queue.dequeue();
        m_inFlight = false;
        if (p.callback)
            p.callback(ok, ok ? mpd::parsePairs(body) : mpd::Pairs{}, ok ? QString() : mpd::ackMessage(ackLine));
        // The callback may have closed the connection or already sent the
        // next command itself (send() writes when nothing is in flight).
        if (!m_device)
            return;
        if (!m_inFlight && !m_queue.isEmpty())
            writeNext();
    }
}
