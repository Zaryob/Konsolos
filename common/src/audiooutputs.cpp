#include "audiooutputs.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

#include <algorithm>
#include <utility>

AudioOutputs::AudioOutputs(QObject *parent) : QObject(parent)
{
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &AudioOutputs::refresh);
}

void AudioOutputs::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    if (active) {
        refresh();
        m_timer.start();
    } else {
        m_timer.stop();
    }
    emit activeChanged();
}

QVariantMap AudioOutputs::current() const
{
    for (const QVariant &output : m_outputs) {
        const QVariantMap map = output.toMap();
        if (map.value(QStringLiteral("current")).toBool())
            return map;
    }
    return {};
}

QString AudioOutputs::codecName(const QString &codec)
{
    static const QHash<QString, QString> names{
        {QStringLiteral("sbc"), QStringLiteral("SBC")},
        {QStringLiteral("sbc_xq"), QStringLiteral("SBC-XQ")},
        {QStringLiteral("aac"), QStringLiteral("AAC")},
        {QStringLiteral("aac_eld"), QStringLiteral("AAC-ELD")},
        {QStringLiteral("aptx"), QStringLiteral("aptX")},
        {QStringLiteral("aptx_hd"), QStringLiteral("aptX HD")},
        {QStringLiteral("aptx_ll"), QStringLiteral("aptX LL")},
        {QStringLiteral("aptx_ll_duplex"), QStringLiteral("aptX LL")},
        {QStringLiteral("ldac"), QStringLiteral("LDAC")},
        {QStringLiteral("faststream"), QStringLiteral("FastStream")},
        {QStringLiteral("cvsd"), QStringLiteral("CVSD")},
        {QStringLiteral("msbc"), QStringLiteral("mSBC")},
        {QStringLiteral("lc3"), QStringLiteral("LC3")},
    };
    return names.value(codec, codec.toUpper());
}

QVariantList AudioOutputs::parse(const QByteArray &json)
{
    QVariantList outputs;
    QString defaultName;
    int wired = 0;

    const QJsonArray objects = QJsonDocument::fromJson(json).array();
    for (const QJsonValue &value : objects) {
        const QJsonObject object = value.toObject();
        const QString type = object.value(QLatin1String("type")).toString();
        if (type == QLatin1String("PipeWire:Interface:Metadata")) {
            if (object.value(QLatin1String("props")).toObject().value(QLatin1String("metadata.name")).toString()
                != QLatin1String("default"))
                continue;
            const QJsonArray entries = object.value(QLatin1String("metadata")).toArray();
            for (const QJsonValue &entry : entries) {
                if (entry[QLatin1String("key")].toString() == QLatin1String("default.audio.sink"))
                    defaultName = entry[QLatin1String("value")][QLatin1String("name")].toString();
            }
            continue;
        }
        if (type != QLatin1String("PipeWire:Interface:Node"))
            continue;
        const QJsonObject info = object.value(QLatin1String("info")).toObject();
        const QJsonObject props = info.value(QLatin1String("props")).toObject();
        if (props.value(QLatin1String("media.class")).toString() != QLatin1String("Audio/Sink"))
            continue;

        const bool bluetooth = props.value(QLatin1String("device.api")).toString() == QLatin1String("bluez5");
        if (!bluetooth)
            ++wired;
        const QString name = props.value(QLatin1String("node.name")).toString();
        const QString description = props.value(QLatin1String("node.description")).toString();
        // Filled in only while something plays.
        const QJsonObject params = info.value(QLatin1String("params")).toObject();
        const QJsonArray formats = params.value(QLatin1String("Format")).toArray();
        double delayNs = 0;
        const QJsonArray latencies = params.value(QLatin1String("Latency")).toArray();
        for (const QJsonValue &latency : latencies)
            delayNs = std::max(delayNs, latency[QLatin1String("maxNs")].toDouble());
        outputs.append(QVariantMap{
            {QStringLiteral("id"), object.value(QLatin1String("id")).toInt()},
            {QStringLiteral("name"), name},
            {QStringLiteral("label"), description.isEmpty() ? name : description},
            {QStringLiteral("bluetooth"), bluetooth},
            {QStringLiteral("address"), props.value(QLatin1String("api.bluez5.address")).toString().toUpper()},
            {QStringLiteral("codec"), codecName(props.value(QLatin1String("api.bluez5.codec")).toString())},
            {QStringLiteral("profile"), props.value(QLatin1String("api.bluez5.profile")).toString()},
            {QStringLiteral("rate"), formats.isEmpty() ? 0 : formats.first()[QLatin1String("rate")].toInt()},
            {QStringLiteral("delay"), qRound(delayNs / 1e6)},
            {QStringLiteral("current"), false},
        });
    }

    // Bluetooth first. The only other output is the speaker; the name PipeWire gives it
    // ("Built-in Audio Digital Stereo (HDMI)") helps only when there are several.
    std::stable_sort(outputs.begin(), outputs.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("bluetooth")).toBool()
            && !b.toMap().value(QStringLiteral("bluetooth")).toBool();
    });
    for (QVariant &output : outputs) {
        QVariantMap map = output.toMap();
        if (!map.value(QStringLiteral("bluetooth")).toBool() && wired == 1)
            map.insert(QStringLiteral("label"), tr("Hoparlör"));
        map.insert(QStringLiteral("current"),
                   !defaultName.isEmpty() && map.value(QStringLiteral("name")).toString() == defaultName);
        output = map;
    }
    return outputs;
}

void AudioOutputs::apply(const QVariantList &outputs)
{
    if (m_outputs == outputs)
        return;
    m_outputs = outputs;
    emit changed();
}

void AudioOutputs::refresh()
{
    if (m_dump) {
        m_again = true;
        return;
    }
    m_dump = new QProcess(this);
    connect(m_dump, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_dump->deleteLater();
        m_dump = nullptr;
        apply({});
    });
    connect(m_dump, &QProcess::finished, this, [this] {
        const QByteArray json = m_dump->readAllStandardOutput();
        m_dump->deleteLater();
        m_dump = nullptr;
        apply(parse(json));
        if (m_again) {
            m_again = false;
            refresh();
        }
    });
    m_dump->start(QStringLiteral("pw-dump"), QStringList());
}

void AudioOutputs::select(int id)
{
    auto *process = new QProcess(this);
    const auto done = [this, process](bool ok) {
        process->deleteLater();
        if (!ok)
            emit selectFailed();
        refresh();
    };
    connect(process, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done(false);
    });
    connect(process, &QProcess::finished, this, [done](int code) { done(code == 0); });
    process->start(QStringLiteral("wpctl"), {QStringLiteral("set-default"), QString::number(id)});
}

bool AudioOutputs::selectSpeaker()
{
    for (const QVariant &output : std::as_const(m_outputs)) {
        const QVariantMap map = output.toMap();
        if (map.value(QStringLiteral("bluetooth")).toBool())
            continue;
        select(map.value(QStringLiteral("id")).toInt());
        return true;
    }
    return false;
}
