#pragma once

#include "localserver.h"

#include <QNetworkAccessManager>

// Hands a podcast episode to MPD. MPD jumps only in files whose server says "Accept-Ranges",
// and many podcast servers can do it without saying so. A connection that breaks, for
// instance in a long pause, goes on from the byte where it stopped.
class FileRelay : public LocalServer
{
    Q_OBJECT

public:
    using LocalServer::LocalServer;

protected:
    void stream(QTcpSocket *socket, const QString &source, qint64 from) override;

private:
    QNetworkAccessManager m_net;
};
