#pragma once

#include "localserver.h"

// Reads an HLS station with ffmpeg and hands it to MPD as one plain stream.
// MPD's own hls+https:// input loses data and stops after a while.
class HlsRelay : public LocalServer
{
    Q_OBJECT

public:
    using LocalServer::LocalServer;

    static QStringList arguments(const QString &source);

protected:
    void stream(QTcpSocket *socket, const QString &source, qint64 from) override;
};
