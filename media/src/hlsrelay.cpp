#include "hlsrelay.h"

#include <QProcess>
#include <QTcpSocket>

namespace {

// About four minutes of a station: a player that stopped reading is let go.
constexpr qint64 kLongestWait = 4 * 1024 * 1024;

} // namespace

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

void HlsRelay::stream(QTcpSocket *socket, const QString &source, qint64)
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
    ffmpeg->start(program.isEmpty() ? QStringLiteral("ffmpeg") : QString::fromLocal8Bit(program), arguments(source));
}
