// Minimal HTTP/1.1 client for talking to llama-server on this machine.
//
// The endpoint is either "unix:/path/to/socket" or "http://127.0.0.1:port".
// QNetworkAccessManager cannot use Unix sockets, hence this small client:
// one request per connection, "Connection: close", Content-Length or chunked
// bodies.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <QIODevice>

class HttpTransport : public QObject
{
    Q_OBJECT

public:
    explicit HttpTransport(QObject *parent = nullptr);
    ~HttpTransport() override;

    void setEndpoint(const QString &endpoint) { m_endpoint = endpoint; }
    QString endpoint() const { return m_endpoint; }

    // Starts a request; a running one is aborted first.
    void request(const QByteArray &method, const QByteArray &path,
                 const QByteArray &body = {}, int timeoutMs = 60000);
    void abort();
    bool busy() const { return m_device != nullptr; }

    // Splits a raw response into status and decoded body. -1 when malformed.
    static int parseResponse(const QByteArray &raw, QByteArray *body);

signals:
    void finished(int status, const QByteArray &body);
    void failed(const QString &reason);

private:
    void onConnected();
    void onReadyRead();
    void onDisconnected();
    void fail(const QString &reason);
    void cleanup();

    QString m_endpoint;
    QPointer<QIODevice> m_device;
    QByteArray m_outgoing;
    QByteArray m_incoming;
    QTimer m_timeout;
    bool m_done = false;
};
