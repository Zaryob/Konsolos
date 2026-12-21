#pragma once

#include <QList>
#include <QObject>

class QTimer;

// Paneli DRM DPMS ile gerçekten kapatır/açar. Yalnızca eglfs altında ve
// konsolos-shell'in sahip olduğu DRM master fd'si bulunursa çalışır.
class DisplayPower : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool off READ off WRITE setOff NOTIFY offChanged)

public:
    explicit DisplayPower(QObject *parent = nullptr);
    ~DisplayPower() override;

    bool available() const { return m_available; }
    bool off() const { return m_off; }

    Q_INVOKABLE void setOff(bool off);

signals:
    void offChanged();

private:
    bool init();
    bool apply(bool off);
    void scheduleRetry();
    void turnOnNow();
    static int findMasterFd();

    struct Connector {
        quint32 id = 0;
        quint32 dpmsProperty = 0;
    };

    bool m_available = false;
    bool m_off = false;
    int m_fd = -1;
    int m_retries = 0;
    QList<Connector> m_connectors;
    QTimer *m_retryTimer = nullptr;
};
