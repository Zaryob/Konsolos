#include "filerelay.h"

#include "web.h"

#include <QNetworkReply>
#include <QPointer>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QTimer>

namespace {

constexpr qint64 kAhead = 512 * 1024;       // waiting for MPD to read it
constexpr int kTries = 5;                   // without a single byte in between

// One request of MPD, and the requests to the web it takes.
class Transfer : public QObject
{
public:
    Transfer(QTcpSocket *socket, QNetworkAccessManager *net, const QUrl &url, qint64 from)
        : QObject(socket), m_socket(socket), m_net(net), m_url(url), m_ranged(from >= 0), m_at(qMax<qint64>(0, from))
    {
        connect(socket, &QTcpSocket::bytesWritten, this, &Transfer::pump);
        connect(socket, &QTcpSocket::disconnected, this, &Transfer::drop);
        fetch();
    }

private:
    void fetch()
    {
        QNetworkRequest request = web::request(m_url);
        request.setRawHeader("Range", "bytes=" + QByteArray::number(m_at) + '-');
        request.setRawHeader("Accept-Encoding", "identity");
        m_reply = m_net->get(request);
        m_reply->setParent(this);
        m_reply->setReadBufferSize(kAhead);
        connect(m_reply, &QNetworkReply::metaDataChanged, this, &Transfer::begin);
        connect(m_reply, &QNetworkReply::readyRead, this, &Transfer::pump);
        connect(m_reply, &QNetworkReply::finished, this, &Transfer::finished);
    }

    // The answer to MPD waits for the first answer of the web.
    void begin()
    {
        const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (m_checked || (status != 200 && status != 206))
            return;
        m_checked = true;
        if (status == 200 && m_at > 0) {
            // This server cannot jump: from here on every byte would be the wrong one.
            end("416 Range Not Satisfiable");
            return;
        }
        if (m_answered)
            return;
        m_answered = true;
        static const QRegularExpression range(QStringLiteral("/(\\d+)\\s*$"));
        const QRegularExpressionMatch match = range.match(QString::fromLatin1(m_reply->rawHeader("Content-Range")));
        m_size = status == 206 && match.hasMatch() ? match.captured(1).toLongLong()
                                                   : m_reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        QByteArray head = m_ranged ? "HTTP/1.1 206 Partial Content\r\n" : "HTTP/1.1 200 OK\r\n";
        const QByteArray type = m_reply->header(QNetworkRequest::ContentTypeHeader).toByteArray().simplified();
        head += "Connection: close\r\nContent-Type: " + (type.isEmpty() ? QByteArray("audio/mpeg") : type) + "\r\n";
        if (status == 206)
            head += "Accept-Ranges: bytes\r\n";
        if (m_size > 0)
            head += "Content-Length: " + QByteArray::number(m_size - m_at) + "\r\n";
        if (m_ranged)
            head += "Content-Range: bytes " + QByteArray::number(m_at) + '-' + QByteArray::number(m_size - 1) + '/'
                    + QByteArray::number(m_size) + "\r\n";
        m_socket->write(head + "\r\n");
    }

    void pump()
    {
        const qint64 room = kAhead - m_socket->bytesToWrite();
        if (m_waiting && room > 0) {
            m_waiting = false;
            fetch();
            return;
        }
        if (!m_reply || !m_answered || !m_checked)
            return;
        if (room > 0) {
            const QByteArray data = m_reply->read(room);
            if (!data.isEmpty()) {
                m_at += data.size();
                m_failures = 0;
                m_socket->write(data);
            }
        }
        if (m_done && m_reply->bytesAvailable() == 0)
            next();
    }

    void finished()
    {
        m_done = true;
        const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 400) {
            qWarning("podcast: the server answered %d", status);
            end(QByteArray::number(status) + " Error");
            return;
        }
        if (!m_checked)
            next();
        else
            pump();
    }

    // The web has nothing more: the end of the file, or a connection to be made again.
    void next()
    {
        const bool complete = m_answered && (m_size > 0 ? m_at >= m_size : m_reply->error() == QNetworkReply::NoError);
        m_reply->deleteLater();
        m_reply = nullptr;
        m_done = m_checked = false;
        // MPD is paused, and the server got tired of it: no use to ask again before MPD does.
        if (!complete && m_socket->bytesToWrite() >= kAhead) {
            m_waiting = true;
            return;
        }
        if (complete || ++m_failures > kTries) {
            end(complete ? QByteArray() : QByteArray("504 Gateway Timeout"));
            return;
        }
        QTimer::singleShot(m_failures * 500, this, [this] {
            if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState)
                fetch();
        });
    }

    void end(const QByteArray &status)
    {
        drop();
        if (!m_answered && !status.isEmpty())
            m_socket->write("HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
        m_answered = true;
        m_socket->disconnectFromHost();
    }

    void drop()
    {
        if (!m_reply)
            return;
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply = nullptr;
    }

    QPointer<QTcpSocket> m_socket;
    QNetworkAccessManager *m_net;
    QUrl m_url;
    bool m_ranged;
    qint64 m_at;                    // the next byte MPD gets
    qint64 m_size = 0;
    QNetworkReply *m_reply = nullptr;
    bool m_answered = false;        // MPD has its header
    bool m_checked = false;         // this reply begins at m_at
    bool m_done = false;            // this reply is complete
    bool m_waiting = false;         // for MPD to read, before the next request
    int m_failures = 0;
};

} // namespace

void FileRelay::stream(QTcpSocket *socket, const QString &source, qint64 from)
{
    new Transfer(socket, &m_net, QUrl(source), from);
}
