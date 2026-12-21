#pragma once

#include <QObject>
#include <QProcess>
#include <QString>

namespace konsolosnet {

struct TailscaleInfo {
    bool valid = false;
    QString backendState;
    QString selfIp;
    int peerCount = 0;
};

TailscaleInfo parseTailscaleJson(const QByteArray &json);
QString tailscaleStateText(const QString &backendState);

class TailscaleStatus : public QObject
{
    Q_OBJECT

public:
    explicit TailscaleStatus(QObject *parent = nullptr);
    ~TailscaleStatus() override;

    void refresh();
    void stop();

    bool available() const { return m_available; }
    bool running() const { return m_running; }
    QString backendState() const { return m_backendState; }
    QString stateText() const { return tailscaleStateText(m_backendState); }
    QString selfIp() const { return m_selfIp; }
    int peerCount() const { return m_peerCount; }
    QString commandLine() const;

signals:
    void changed();
    void unavailable(const QString &message);

private:
    void handleFinished();

    QProcess m_process;
    QByteArray m_output;
    QString m_backendState;
    QString m_selfIp;
    int m_peerCount = 0;
    bool m_available = true;
    bool m_running = false;
};

} // namespace konsolosnet
