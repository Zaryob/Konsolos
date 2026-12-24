#include "volumecontrol.h"

#include <QProcess>
#include <QRegularExpression>

static const QString sink = QStringLiteral("@DEFAULT_AUDIO_SINK@");

VolumeControl::VolumeControl(QObject *parent) : QObject(parent) {}

bool VolumeControl::parse(const QString &text, int *percent, bool *muted)
{
    static const QRegularExpression line(QStringLiteral(R"(Volume:\s*([0-9]+(?:\.[0-9]+)?))"));
    const QRegularExpressionMatch match = line.match(text);
    if (!match.hasMatch())
        return false;
    *percent = qRound(match.captured(1).toDouble() * 100);
    *muted = text.contains(QLatin1String("[MUTED]"));
    return true;
}

void VolumeControl::refresh()
{
    auto *process = new QProcess(this);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        m_available = false;
        emit changed();
    });
    connect(process, &QProcess::finished, this, [this, process] {
        process->deleteLater();
        if (m_applying || m_wanted >= 0)
            return;        // a newer value is on its way
        int percent = m_percent;
        bool muted = m_muted;
        m_available = parse(QString::fromUtf8(process->readAllStandardOutput()), &percent, &muted);
        m_percent = percent;
        m_muted = muted;
        emit changed();
    });
    process->start(QStringLiteral("wpctl"), {QStringLiteral("get-volume"), sink});
}

void VolumeControl::setPercent(int percent)
{
    if (!m_available)
        return;
    m_percent = qBound(0, percent, 100);
    m_wanted = m_percent;
    emit changed();
    apply();
}

// One wpctl at a time: a held key would otherwise start dozens, in no certain order.
void VolumeControl::apply()
{
    if (m_applying || m_wanted < 0)
        return;
    const QString value = QString::number(m_wanted) + QLatin1Char('%');
    m_wanted = -1;
    run({QStringLiteral("set-volume"), sink, value});
}

void VolumeControl::step(int percent)
{
    m_step += percent;
    if (!m_applying)
        applyStep();
}

void VolumeControl::applyStep()
{
    if (m_step == 0)
        return;
    const QString value = QString::number(qAbs(m_step)) + (m_step > 0 ? QLatin1String("%+") : QLatin1String("%-"));
    m_step = 0;
    run({QStringLiteral("set-volume"), sink, value, QStringLiteral("-l"), QStringLiteral("1.0")});
}

void VolumeControl::toggleMute()
{
    if (!m_available || m_applying)
        return;
    m_muted = !m_muted;
    emit changed();
    run({QStringLiteral("set-mute"), sink, m_muted ? QStringLiteral("1") : QStringLiteral("0")});
}

void VolumeControl::run(const QStringList &arguments)
{
    m_applying = true;
    auto *process = new QProcess(this);
    const auto done = [this, process] {
        process->deleteLater();
        m_applying = false;
        if (m_wanted >= 0)
            apply();
        else if (m_step != 0)
            applyStep();
        else
            refresh();
    };
    connect(process, &QProcess::finished, this, done);
    connect(process, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done();
    });
    process->start(QStringLiteral("wpctl"), arguments);
}
