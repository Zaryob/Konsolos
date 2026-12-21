#include "tailscalestatus.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStandardPaths>

namespace konsolosnet {

TailscaleInfo parseTailscaleJson(const QByteArray &json)
{
    TailscaleInfo info;

    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return info;

    const QJsonObject root = doc.object();
    info.backendState = root.value(QStringLiteral("BackendState")).toString();

    const QJsonArray addresses = root.value(QStringLiteral("Self")).toObject()
                                     .value(QStringLiteral("TailscaleIPs")).toArray();
    if (!addresses.isEmpty())
        info.selfIp = addresses.at(0).toString();

    info.peerCount = root.value(QStringLiteral("Peer")).toObject().size();
    info.valid = true;
    return info;
}

QString tailscaleStateText(const QString &backendState)
{
    if (backendState == QLatin1String("Running"))
        return QCoreApplication::translate("TailscaleStatus", "bağlı");
    if (backendState == QLatin1String("Starting"))
        return QCoreApplication::translate("TailscaleStatus", "başlıyor");
    if (backendState == QLatin1String("Stopped"))
        return QCoreApplication::translate("TailscaleStatus", "kapalı");
    if (backendState == QLatin1String("NeedsLogin"))
        return QCoreApplication::translate("TailscaleStatus", "giriş gerekli");
    if (backendState == QLatin1String("NeedsMachineAuth"))
        return QCoreApplication::translate("TailscaleStatus", "onay bekliyor");
    if (backendState.isEmpty())
        return QCoreApplication::translate("TailscaleStatus", "bilinmiyor");
    return backendState;
}

TailscaleStatus::TailscaleStatus(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyRead, this, [this] { m_output += m_process.readAll(); });
    connect(&m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int exitCode, QProcess::ExitStatus status) {
        Q_UNUSED(exitCode)
        Q_UNUSED(status)
        handleFinished();
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || !m_running)
            return;
        m_running = false;
        m_available = false;
        emit unavailable(tr("tailscale kurulu değil"));
    });
}

TailscaleStatus::~TailscaleStatus()
{
    if (m_process.state() != QProcess::NotRunning)
        m_process.kill();
}

QString TailscaleStatus::commandLine() const
{
    return QStringLiteral("tailscale status --json");
}

void TailscaleStatus::refresh()
{
    if (m_running)
        return;

    m_available = !QStandardPaths::findExecutable(QStringLiteral("tailscale")).isEmpty();
    if (!m_available) {
        emit unavailable(tr("tailscale kurulu değil"));
        return;
    }

    m_output.clear();
    m_running = true;
    m_process.start(QStringLiteral("tailscale"),
                    { QStringLiteral("status"), QStringLiteral("--json") });
}

void TailscaleStatus::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_process.kill();
}

void TailscaleStatus::handleFinished()
{
    m_output += m_process.readAll();
    m_running = false;

    const TailscaleInfo info = parseTailscaleJson(m_output);
    if (!info.valid)
        return;

    m_backendState = info.backendState;
    m_selfIp = info.selfIp;
    m_peerCount = info.peerCount;
    emit changed();
}

} // namespace konsolosnet
