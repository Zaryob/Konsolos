#include "localserver.h"

#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUuid>

static constexpr qsizetype kLongestRequest = 8 * 1024;

LocalServer::LocalServer(QObject *parent)
    : QObject(parent)
{
}

QString LocalServer::open(const QString &source)
{
    if (!m_server) {
        m_server = new QTcpServer(this);
        connect(m_server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = m_server->nextPendingConnection())
                serve(socket);
        });
    }
    if (!m_server->isListening() && !m_server->listen(QHostAddress::LocalHost)) {
        qWarning("media: cannot listen: %s", qPrintable(m_server->errorString()));
        return {};
    }
    m_source = source;
    m_path = '/' + QUuid::createUuid().toByteArray(QUuid::Id128);
    return QStringLiteral("http://127.0.0.1:%1%2").arg(m_server->serverPort()).arg(QLatin1String(m_path));
}

void LocalServer::refuse(QTcpSocket *socket, const char *status)
{
    socket->write(QByteArray("HTTP/1.0 ") + status + "\r\nContent-Length: 0\r\n\r\n");
    socket->disconnectFromHost();
}

void LocalServer::serve(QTcpSocket *socket)
{
    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
        const QByteArray request = socket->peek(kLongestRequest);
        if (!request.contains("\r\n\r\n")) {
            if (request.size() >= kLongestRequest)
                socket->abort();
            return;
        }
        disconnect(socket, &QTcpSocket::readyRead, this, nullptr);
        if (!request.startsWith("GET " + m_path + ' ')) {
            refuse(socket, "404 Not Found");
            return;
        }
        static const QRegularExpression range(QStringLiteral("\r\nRange: *bytes=(\\d+)-"),
                                              QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch match = range.match(QString::fromLatin1(request));
        stream(socket, m_source, match.hasMatch() ? match.captured(1).toLongLong() : -1);
    });
}
