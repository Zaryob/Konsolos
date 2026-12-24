#pragma once

#include <QObject>
#include <QString>

class QTcpServer;
class QTcpSocket;

// Hands one stream to MPD over HTTP. Listens on this machine only, under an address that
// cannot be guessed and that changes with every open().
class LocalServer : public QObject
{
    Q_OBJECT

public:
    explicit LocalServer(QObject *parent = nullptr);

    // The local address that plays `source` (http or https); empty if there is none.
    QString open(const QString &source);

protected:
    // `from` is the first byte that is wanted, -1 when the request names none.
    virtual void stream(QTcpSocket *socket, const QString &source, qint64 from) = 0;
    static void refuse(QTcpSocket *socket, const char *status);

private:
    void serve(QTcpSocket *socket);

    QTcpServer *m_server = nullptr;
    QString m_source;
    QByteArray m_path;
};
