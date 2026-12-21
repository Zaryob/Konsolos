#include "sshsessioninfo.h"

#include <QAbstractSocket>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QTimer>

namespace {

QString expandHome(const QString &path)
{
    if (path == QLatin1String("~"))
        return QDir::homePath();
    if (path.startsWith(QLatin1String("~/")))
        return QDir::homePath() + path.mid(1);
    return path;
}

QString portFromToken(const QString &token)
{
    const QString value = token.trimmed();
    if (value.isEmpty())
        return {};

    if (value.startsWith(QLatin1Char('['))) {
        const qsizetype close = value.indexOf(QLatin1Char(']'));
        if (close < 0)
            return {};
        const QString rest = value.mid(close + 1);
        if (!rest.startsWith(QLatin1Char(':')))
            return {};
        return rest.mid(1);
    }

    const qsizetype colon = value.lastIndexOf(QLatin1Char(':'));
    if (colon >= 0)
        return value.mid(colon + 1);
    return value;
}

} // namespace

namespace konsolosterm {

QString SshGInfo::target() const
{
    if (user.isEmpty())
        return hostname;
    if (hostname.isEmpty())
        return user;
    return user + QLatin1Char('@') + hostname;
}

bool SshGInfo::hasProxy() const
{
    const QString jump = proxyJump.trimmed();
    return (!jump.isEmpty() && jump.compare(QLatin1String("none"), Qt::CaseInsensitive) != 0)
           || !proxyCommand.trimmed().isEmpty();
}

SshGInfo parseSshGOutput(const QString &text)
{
    SshGInfo info;
    const QStringList lines = text.split(QLatin1Char('\n'));

    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty())
            continue;

        qsizetype split = 0;
        while (split < line.size() && !line.at(split).isSpace())
            ++split;

        const QString key = line.left(split).toLower();
        const QString value = line.mid(split).trimmed();
        if (key.isEmpty() || value.isEmpty())
            continue;

        if (key == QLatin1String("user")) {
            info.user = value;
        } else if (key == QLatin1String("hostname")) {
            info.hostname = value;
        } else if (key == QLatin1String("port")) {
            bool ok = false;
            const int port = value.toInt(&ok);
            if (ok && port > 0)
                info.port = port;
        } else if (key == QLatin1String("identityfile")) {
            info.identityFiles.append(value);
        } else if (key == QLatin1String("localforward")) {
            info.localForwards.append(value);
        } else if (key == QLatin1String("remotecommand")) {
            info.remoteCommand = value;
        } else if (key == QLatin1String("proxyjump")) {
            info.proxyJump = value;
        } else if (key == QLatin1String("proxycommand")) {
            info.proxyCommand = value;
        }
    }

    if (info.port <= 0)
        info.port = 22;
    return info;
}

QString sshKeyLabel(const QStringList &identityFiles,
                    const std::function<bool(const QString &)> &exists)
{
    const auto fileExists = [&exists](const QString &path) {
        if (exists)
            return exists(path);
        return QFileInfo::exists(path);
    };

    for (const QString &raw : identityFiles) {
        const QString path = expandHome(raw.trimmed());
        if (path.isEmpty() || path == QLatin1String("none"))
            continue;
        if (!fileExists(path))
            continue;

        const QString name = QFileInfo(path).fileName().toLower();
        if (name.contains(QLatin1String("ed25519")))
            return QStringLiteral("ed25519");
        if (name.contains(QLatin1String("ecdsa")))
            return QStringLiteral("ecdsa");
        if (name.contains(QLatin1String("rsa")))
            return QStringLiteral("rsa");
        return {};
    }
    return {};
}

QString sshForwardSummary(const QStringList &localForwards)
{
    QStringList items;
    for (const QString &raw : localForwards) {
        const QStringList tokens = raw.split(QRegularExpression(QStringLiteral("\\s+")),
                                             Qt::SkipEmptyParts);
        if (tokens.size() < 2)
            continue;

        const QString local = portFromToken(tokens.at(0));
        const QString remote = portFromToken(tokens.at(1));
        if (local.isEmpty() || remote.isEmpty())
            continue;
        items.append(QStringLiteral("L %1 → %2").arg(local, remote));
    }
    return items.join(QStringLiteral(" · "));
}

QString sshTmuxName(const QString &remoteCommand)
{
    const QStringList tokens = remoteCommand.split(QRegularExpression(QStringLiteral("\\s+")),
                                                   Qt::SkipEmptyParts);
    for (qsizetype i = 0; i + 1 < tokens.size(); ++i) {
        if (tokens.at(i) != QLatin1String("-s"))
            continue;

        QString name = tokens.at(i + 1);
        while (name.size() >= 2
               && ((name.startsWith(QLatin1Char('\'')) && name.endsWith(QLatin1Char('\'')))
                   || (name.startsWith(QLatin1Char('"')) && name.endsWith(QLatin1Char('"'))))) {
            name = name.mid(1, name.size() - 2);
        }
        return name;
    }
    return {};
}

} // namespace konsolosterm

SshSessionInfo::SshSessionInfo(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
    , m_latencyTimer(new QTimer(this))
    , m_durationTimer(new QTimer(this))
{
    m_latencyTimer->setInterval(15000);
    connect(m_latencyTimer, &QTimer::timeout, this, &SshSessionInfo::probeLatency);

    m_durationTimer->setInterval(1000);
    connect(m_durationTimer, &QTimer::timeout, this, &SshSessionInfo::updateDuration);

    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int, QProcess::ExitStatus status) {
                if (m_queryAlias != m_alias)
                    return;
                if (status == QProcess::NormalExit)
                    applyOutput(QString::fromUtf8(m_process->readAllStandardOutput()));
            });
}

SshSessionInfo::~SshSessionInfo()
{
    if (m_latencyTimer)
        m_latencyTimer->stop();
    if (m_durationTimer)
        m_durationTimer->stop();
    abortLatencyProbe();
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(100);
    }
}

void SshSessionInfo::setAlias(const QString &alias)
{
    if (m_alias == alias)
        return;

    m_alias = alias;
    emit aliasChanged();

    if (m_process->state() != QProcess::NotRunning) {
        m_queryAlias.clear();
        m_process->kill();
        m_process->waitForFinished(100);
    }

    resetInfo();
    if (!m_alias.isEmpty())
        startQuery();
}

QString SshSessionInfo::target() const
{
    const QString value = m_info.target();
    return value.isEmpty() ? m_alias : value;
}

QString SshSessionInfo::hostname() const
{
    return m_info.hostname.isEmpty() ? m_alias : m_info.hostname;
}

int SshSessionInfo::port() const
{
    return m_info.port > 0 ? m_info.port : 22;
}

QString SshSessionInfo::latencyText() const
{
    if (m_hasProxy || m_latencyMs < 0)
        return {};
    return tr("%1 ms").arg(m_latencyMs);
}

void SshSessionInfo::setActive(bool active)
{
    if (m_active == active)
        return;

    m_active = active;
    emit activeChanged();

    if (m_active && !m_hasProxy) {
        probeLatency();
        m_latencyTimer->start();
    } else {
        m_latencyTimer->stop();
        abortLatencyProbe();
    }
}

void SshSessionInfo::beginSession()
{
    if (!m_sessionElapsed.isValid())
        m_sessionElapsed.start();
    updateDuration();
    if (!m_durationTimer->isActive())
        m_durationTimer->start();
}

void SshSessionInfo::startQuery()
{
    const QString ssh = QStandardPaths::findExecutable(QStringLiteral("ssh"));
    if (ssh.isEmpty())
        return;

    m_queryAlias = m_alias;
    m_process->setProgram(ssh);
    m_process->setArguments({QStringLiteral("-G"), QStringLiteral("--"), m_alias});
    m_process->start();
}

void SshSessionInfo::resetInfo()
{
    m_info = konsolosterm::SshGInfo();
    m_info.hostname = m_alias;
    m_info.port = 22;
    m_keyLabel.clear();
    m_forwards.clear();
    m_tmuxName.clear();
    m_hasProxy = false;
    emit infoChanged();
    clearLatency();
}

void SshSessionInfo::applyOutput(const QString &text)
{
    konsolosterm::SshGInfo info = konsolosterm::parseSshGOutput(text);
    if (info.hostname.isEmpty())
        info.hostname = m_alias;
    if (info.port <= 0)
        info.port = 22;

    m_info = info;
    m_keyLabel = konsolosterm::sshKeyLabel(info.identityFiles);
    m_forwards = konsolosterm::sshForwardSummary(info.localForwards);
    m_tmuxName = konsolosterm::sshTmuxName(info.remoteCommand);
    m_hasProxy = info.hasProxy();

    emit infoChanged();

    if (m_hasProxy) {
        m_latencyTimer->stop();
        abortLatencyProbe();
        clearLatency();
    } else if (m_active) {
        probeLatency();
        m_latencyTimer->start();
    }
}

void SshSessionInfo::updateDuration()
{
    if (!m_sessionElapsed.isValid())
        return;

    const qint64 seconds = m_sessionElapsed.elapsed() / 1000;
    QString text;
    if (seconds < 60) {
        text = tr("%1 sn").arg(seconds);
    } else {
        const qint64 minutes = seconds / 60;
        if (minutes < 60)
            text = tr("%1 dk").arg(minutes);
        else
            text = tr("%1 sa %2 dk").arg(minutes / 60).arg(minutes % 60);
    }

    if (text == m_durationText)
        return;
    m_durationText = text;
    emit durationChanged();
}

void SshSessionInfo::probeLatency()
{
    if (!m_active || m_hasProxy)
        return;

    const QString host = hostname();
    const int portValue = port();
    if (host.isEmpty() || portValue <= 0)
        return;

    abortLatencyProbe();

    auto *socket = new QTcpSocket(this);
    m_latencySocket = socket;
    m_latencyElapsed.start();

    connect(socket, &QTcpSocket::connected, this,
            [this, socket]() { finishLatencyProbe(socket, true); });
    connect(socket, &QTcpSocket::errorOccurred, this,
            [this, socket](QAbstractSocket::SocketError) { finishLatencyProbe(socket, false); });

    QTimer::singleShot(3000, this, [this, socket]() {
        if (m_latencySocket == socket)
            finishLatencyProbe(socket, false);
    });

    socket->connectToHost(host, static_cast<quint16>(portValue));
}

void SshSessionInfo::finishLatencyProbe(QTcpSocket *socket, bool ok)
{
    if (m_latencySocket != socket)
        return;

    m_latencySocket = nullptr;
    const int elapsed = ok ? int(m_latencyElapsed.elapsed()) : -1;
    socket->abort();
    socket->deleteLater();

    if (m_latencyMs == elapsed)
        return;
    m_latencyMs = elapsed;
    emit latencyChanged();
}

void SshSessionInfo::abortLatencyProbe()
{
    if (!m_latencySocket)
        return;
    QTcpSocket *socket = m_latencySocket;
    m_latencySocket = nullptr;
    socket->abort();
    socket->deleteLater();
}

void SshSessionInfo::clearLatency()
{
    if (m_latencyMs < 0)
        return;
    m_latencyMs = -1;
    emit latencyChanged();
}
