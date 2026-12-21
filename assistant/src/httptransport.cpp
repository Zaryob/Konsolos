#include "httptransport.h"

#include <QLocalSocket>
#include <QTcpSocket>
#include <QUrl>

namespace {
constexpr int kMaxResponse = 4 * 1024 * 1024;
}

HttpTransport::HttpTransport(QObject *parent)
    : QObject(parent)
{
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] { fail(QStringLiteral("timeout")); });
}

HttpTransport::~HttpTransport()
{
    cleanup();
}

void HttpTransport::request(const QByteArray &method, const QByteArray &path,
                            const QByteArray &body, int timeoutMs)
{
    abort();
    m_done = false;
    m_incoming.clear();

    // The request is built before connecting: a local socket may report
    // "connected" synchronously from connectToServer().
    const bool local = m_endpoint.startsWith(QLatin1String("unix:"));
    const QUrl url(local ? QString() : m_endpoint);
    if (!local && (!url.isValid() || url.host().isEmpty())) {
        m_done = false;
        fail(QStringLiteral("invalid endpoint"));
        return;
    }
    const QByteArray host = local ? QByteArray("localhost")
                                  : url.host().toUtf8() + ':' + QByteArray::number(url.port(80));
    m_outgoing = method + ' ' + path + " HTTP/1.1\r\nHost: " + host
                 + "\r\nConnection: close\r\nAccept: application/json\r\n";
    if (!body.isEmpty() || method == "POST") {
        m_outgoing += "Content-Type: application/json\r\nContent-Length: "
                      + QByteArray::number(body.size()) + "\r\n";
    }
    m_outgoing += "\r\n" + body;
    m_timeout.start(timeoutMs);

    if (local) {
        auto *s = new QLocalSocket(this);
        m_device = s;
        connect(s, &QLocalSocket::connected, this, &HttpTransport::onConnected);
        connect(s, &QLocalSocket::readyRead, this, &HttpTransport::onReadyRead);
        connect(s, &QLocalSocket::disconnected, this, &HttpTransport::onDisconnected);
        connect(s, &QLocalSocket::errorOccurred, this, [this, s](QLocalSocket::LocalSocketError e) {
            // The peer closing after the response is not an error.
            if (e == QLocalSocket::PeerClosedError)
                return;
            fail(s->errorString());
        });
        s->connectToServer(m_endpoint.mid(5));
    } else {
        auto *s = new QTcpSocket(this);
        m_device = s;
        connect(s, &QTcpSocket::connected, this, &HttpTransport::onConnected);
        connect(s, &QTcpSocket::readyRead, this, &HttpTransport::onReadyRead);
        connect(s, &QTcpSocket::disconnected, this, &HttpTransport::onDisconnected);
        connect(s, &QTcpSocket::errorOccurred, this, [this, s](QAbstractSocket::SocketError e) {
            if (e == QAbstractSocket::RemoteHostClosedError)
                return;
            fail(s->errorString());
        });
        s->connectToHost(url.host(), quint16(url.port(80)));
    }
}

void HttpTransport::abort()
{
    m_done = true;
    cleanup();
}

void HttpTransport::onConnected()
{
    if (m_device)
        m_device->write(m_outgoing);
}

void HttpTransport::onReadyRead()
{
    if (!m_device)
        return;
    m_incoming += m_device->readAll();
    if (m_incoming.size() > kMaxResponse)
        fail(QStringLiteral("response too large"));
}

void HttpTransport::onDisconnected()
{
    if (m_done)
        return;
    if (m_device)
        m_incoming += m_device->readAll();
    QByteArray body;
    const int status = parseResponse(m_incoming, &body);
    m_done = true;
    cleanup();
    if (status < 0)
        emit failed(QStringLiteral("malformed response"));
    else
        emit finished(status, body);
}

void HttpTransport::fail(const QString &reason)
{
    if (m_done)
        return;
    m_done = true;
    cleanup();
    emit failed(reason);
}

void HttpTransport::cleanup()
{
    m_timeout.stop();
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
}

int HttpTransport::parseResponse(const QByteArray &raw, QByteArray *body)
{
    const int headerEnd = raw.indexOf("\r\n\r\n");
    if (headerEnd < 0 || !raw.startsWith("HTTP/1."))
        return -1;
    const QByteArray head = raw.left(headerEnd);
    const QList<QByteArray> lines = head.split('\n');
    const QList<QByteArray> statusLine = lines.first().trimmed().split(' ');
    if (statusLine.size() < 2)
        return -1;
    bool ok = false;
    const int status = statusLine.at(1).toInt(&ok);
    if (!ok)
        return -1;

    bool chunked = false;
    qint64 length = -1;
    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines.at(i).trimmed();
        const int colon = line.indexOf(':');
        if (colon < 0)
            continue;
        const QByteArray name = line.left(colon).trimmed().toLower();
        const QByteArray value = line.mid(colon + 1).trimmed();
        if (name == "transfer-encoding" && value.toLower().contains("chunked"))
            chunked = true;
        else if (name == "content-length")
            length = value.toLongLong();
    }

    QByteArray rest = raw.mid(headerEnd + 4);
    if (chunked) {
        QByteArray out;
        int pos = 0;
        while (pos < rest.size()) {
            const int nl = rest.indexOf("\r\n", pos);
            if (nl < 0)
                return -1;
            const qint64 size = rest.mid(pos, nl - pos).split(';').first().trimmed().toLongLong(&ok, 16);
            if (!ok)
                return -1;
            if (size == 0)
                break;
            pos = nl + 2;
            if (pos + size > rest.size())
                return -1;
            out += rest.mid(pos, size);
            pos += int(size) + 2;
        }
        rest = out;
    } else if (length >= 0) {
        if (rest.size() < length)
            return -1;
        rest.truncate(int(length));
    }
    if (body)
        *body = rest;
    return status;
}
