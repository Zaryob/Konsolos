#include "hlsrelay.h"

#include <QProcess>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUuid>

namespace {

constexpr qsizetype kLongestRequest = 8 * 1024;
// About four minutes of a station: a player that stopped reading is let go.
constexpr qint64 kLongestWait = 4 * 1024 * 1024;

void refuse(QTcpSocket *socket, const char *status)
{
    socket->write(QByteArray("HTTP/1.0 ") + status + "\r\nContent-Length: 0\r\n\r\n");
    socket->disconnectFromHost();
}

} // namespace

HlsRelay::HlsRelay(QObject *parent)
    : QObject(parent)
{
}

QStringList HlsRelay::arguments(const QString &source)
{
    return {QStringLiteral("-nostdin"), QStringLiteral("-v"), QStringLiteral("error"),
            // A playlist names other addresses; none of them may be a file.
            QStringLiteral("-protocol_whitelist"), QStringLiteral("http,https,tcp,tls,crypto"),
            QStringLiteral("-user_agent"), QStringLiteral("Konsolos/" KONSOLOS_VERSION),
            QStringLiteral("-i"), source,
            QStringLiteral("-map"), QStringLiteral("0:a:0"), QStringLiteral("-c"), QStringLiteral("copy"),
            QStringLiteral("-f"), QStringLiteral("mpegts"), QStringLiteral("pipe:1")};
}

QString HlsRelay::open(const QString &source)
{
    if (!m_server) {
        m_server = new QTcpServer(this);
        connect(m_server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = m_server->nextPendingConnection())
                serve(socket);
        });
    }
    if (!m_server->isListening() && !m_server->listen(QHostAddress::LocalHost)) {
        qWarning("radio: cannot listen: %s", qPrintable(m_server->errorString()));
        return {};
    }
    m_source = source;
    m_path = '/' + QUuid::createUuid().toByteArray(QUuid::Id128);
    return QStringLiteral("http://127.0.0.1:%1%2").arg(m_server->serverPort()).arg(QLatin1String(m_path));
}

void HlsRelay::serve(QTcpSocket *socket)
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
        if (request.startsWith("GET " + m_path + ' '))
            stream(socket);
        else
            refuse(socket, "404 Not Found");
    });
}

void HlsRelay::stream(QTcpSocket *socket)
{
    auto *ffmpeg = new QProcess(socket);
    ffmpeg->setStandardInputFile(QProcess::nullDevice());

    // The answer waits for the first sound, so a dead station is an error in MPD.
    connect(ffmpeg, &QProcess::readyReadStandardOutput, socket, [socket, ffmpeg, answered = false]() mutable {
        if (!answered) {
            answered = true;
            // This type makes MPD take its ffmpeg decoder.
            socket->write("HTTP/1.0 200 OK\r\nContent-Type: audio/x-mpd-ffmpeg\r\n\r\n");
            socket->setProperty("answered", true);
        }
        socket->write(ffmpeg->readAllStandardOutput());
        if (socket->bytesToWrite() > kLongestWait)
            socket->abort();
    });
    const auto ended = [socket, ffmpeg] {
        const QByteArray why = ffmpeg->readAllStandardError().trimmed();
        if (socket->state() != QAbstractSocket::ConnectedState)
            return;
        qWarning("radio: ffmpeg stopped: %s", why.isEmpty() ? qPrintable(ffmpeg->errorString()) : why.constData());
        if (socket->property("answered").toBool())
            socket->disconnectFromHost();
        else
            refuse(socket, "502 Bad Gateway");
    };
    connect(ffmpeg, &QProcess::finished, socket, ended);
    connect(ffmpeg, &QProcess::errorOccurred, socket, [ended](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            ended();
    });
    // The socket goes at once; ffmpeg is left to end on its own.
    connect(socket, &QTcpSocket::disconnected, ffmpeg, [ffmpeg] {
        ffmpeg->setParent(nullptr);
        if (ffmpeg->state() == QProcess::NotRunning) {
            ffmpeg->deleteLater();
            return;
        }
        connect(ffmpeg, &QProcess::finished, ffmpeg, &QObject::deleteLater);
        ffmpeg->kill();
    });

    const QByteArray program = qgetenv("KONSOLOS_FFMPEG");
    ffmpeg->start(program.isEmpty() ? QStringLiteral("ffmpeg") : QString::fromLocal8Bit(program), arguments(m_source));
}
