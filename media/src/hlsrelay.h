#pragma once

#include <QObject>
#include <QString>

class QTcpServer;
class QTcpSocket;

// Reads an HLS station with ffmpeg and hands it to MPD as one plain stream.
// MPD's own hls+https:// input loses data and stops after a while.
// Listens on this machine only, under an address that cannot be guessed.
class HlsRelay : public QObject
{
    Q_OBJECT

public:
    explicit HlsRelay(QObject *parent = nullptr);

    // The local address that plays `source` (http or https); empty if there is none.
    QString open(const QString &source);

    static QStringList arguments(const QString &source);

private:
    void serve(QTcpSocket *socket);
    void stream(QTcpSocket *socket);

    QTcpServer *m_server = nullptr;
    QString m_source;
    QByteArray m_path;
};
