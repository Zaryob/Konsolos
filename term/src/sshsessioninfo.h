#ifndef KONSOLOSTERM_SSHSESSIONINFO_H
#define KONSOLOSTERM_SSHSESSIONINFO_H

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include <functional>

class QProcess;
class QTcpSocket;
class QTimer;

namespace konsolosterm {

struct SshGInfo {
    QString user;
    QString hostname;
    int port = 22;
    QStringList identityFiles;
    QStringList localForwards;
    QString remoteCommand;
    QString proxyJump;
    QString proxyCommand;

    QString target() const;
    bool hasProxy() const;
};

SshGInfo parseSshGOutput(const QString &text);
QString sshKeyLabel(const QStringList &identityFiles,
                    const std::function<bool(const QString &)> &exists = {});
QString sshForwardSummary(const QStringList &localForwards);
QString sshTmuxName(const QString &remoteCommand);

} // namespace konsolosterm

class SshSessionInfo : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString alias READ alias WRITE setAlias NOTIFY aliasChanged)
    Q_PROPERTY(QString target READ target NOTIFY infoChanged)
    Q_PROPERTY(QString keyLabel READ keyLabel NOTIFY infoChanged)
    Q_PROPERTY(QString forwards READ forwards NOTIFY infoChanged)
    Q_PROPERTY(QString tmuxName READ tmuxName NOTIFY infoChanged)
    Q_PROPERTY(QString hostname READ hostname NOTIFY infoChanged)
    Q_PROPERTY(int port READ port NOTIFY infoChanged)
    Q_PROPERTY(bool hasProxy READ hasProxy NOTIFY infoChanged)
    Q_PROPERTY(int latencyMs READ latencyMs NOTIFY latencyChanged)
    Q_PROPERTY(QString latencyText READ latencyText NOTIFY latencyChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY durationChanged)
    Q_PROPERTY(bool active READ isActive WRITE setActive NOTIFY activeChanged)

public:
    explicit SshSessionInfo(QObject *parent = nullptr);
    ~SshSessionInfo() override;

    QString alias() const { return m_alias; }
    void setAlias(const QString &alias);

    QString target() const;
    QString keyLabel() const { return m_keyLabel; }
    QString forwards() const { return m_forwards; }
    QString tmuxName() const { return m_tmuxName; }
    QString hostname() const;
    int port() const;
    bool hasProxy() const { return m_hasProxy; }

    int latencyMs() const { return m_latencyMs; }
    QString latencyText() const;
    QString durationText() const { return m_durationText; }

    bool isActive() const { return m_active; }
    void setActive(bool active);

    void beginSession();

signals:
    void aliasChanged();
    void infoChanged();
    void latencyChanged();
    void durationChanged();
    void activeChanged();

private:
    void startQuery();
    void resetInfo();
    void applyOutput(const QString &text);
    void updateDuration();
    void probeLatency();
    void finishLatencyProbe(QTcpSocket *socket, bool ok);
    void abortLatencyProbe();
    void clearLatency();

    QProcess *m_process = nullptr;
    QTimer *m_latencyTimer = nullptr;
    QTimer *m_durationTimer = nullptr;
    QTcpSocket *m_latencySocket = nullptr;
    QElapsedTimer m_latencyElapsed;
    QElapsedTimer m_sessionElapsed;
    konsolosterm::SshGInfo m_info;
    QString m_alias;
    QString m_queryAlias;
    QString m_keyLabel;
    QString m_forwards;
    QString m_tmuxName;
    QString m_durationText;
    int m_latencyMs = -1;
    bool m_hasProxy = false;
    bool m_active = false;
};

#endif
