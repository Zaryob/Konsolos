#include "audiooutputs.h"

#include <QtTest>

namespace {

QByteArray dump(const QByteArray &nodes, const QByteArray &defaultSink)
{
    return "[" + nodes + R"J({"id":40,"type":"PipeWire:Interface:Metadata","props":{"metadata.name":"default"},
        "metadata":[{"subject":0,"key":"default.audio.sink","type":"Spa:String:JSON","value":{"name":")J"
        + defaultSink + R"J("}}]}])J";
}
const QByteArray hdmi =
    R"J({"id":55,"type":"PipeWire:Interface:Node","info":{"params":{"Format":[]},"props":{"media.class":"Audio/Sink",
        "device.api":"alsa","node.name":"alsa_output.hdmi","node.description":"Built-in Audio Digital Stereo (HDMI)"}}},)J";
const QByteArray headset =
    R"J({"id":71,"type":"PipeWire:Interface:Node","info":{"params":{"Format":[{"rate":48000,"channels":2}],
        "Latency":[{"direction":"Input","minNs":0,"maxNs":212000000},{"direction":"Output","maxNs":0}]},
        "props":{"media.class":"Audio/Sink","device.api":"bluez5","node.name":"bluez_output.9C_1B_00_00_00_3E.1",
        "node.description":"Test Buds","api.bluez5.address":"9c:1b:00:00:00:3e","api.bluez5.codec":"sbc_xq",
        "api.bluez5.profile":"a2dp-sink"}}},)J";
const QByteArray usb =
    R"J({"id":60,"type":"PipeWire:Interface:Node","info":{"props":{"media.class":"Audio/Sink",
        "device.api":"alsa","node.name":"alsa_output.usb","node.description":"USB Audio"}}},)J";
const QByteArray microphone =
    R"J({"id":61,"type":"PipeWire:Interface:Node","info":{"props":{"media.class":"Audio/Source",
        "node.name":"alsa_input.usb"}}},)J";

} // namespace

class AudioOutputsTest : public QObject
{
    Q_OBJECT

private slots:
    void headsetComesFirst()
    {
        const QVariantList list = AudioOutputs::parse(dump(hdmi + microphone + headset, "bluez_output.9C_1B_00_00_00_3E.1"));
        QCOMPARE(list.size(), 2);
        const QVariantMap first = list.at(0).toMap();
        QCOMPARE(first.value("id").toInt(), 71);
        QCOMPARE(first.value("label").toString(), QStringLiteral("Test Buds"));
        QCOMPARE(first.value("address").toString(), QStringLiteral("9C:1B:00:00:00:3E"));
        QCOMPARE(first.value("codec").toString(), QStringLiteral("SBC-XQ"));
        QCOMPARE(first.value("rate").toInt(), 48000);
        QCOMPARE(first.value("delay").toInt(), 212);
        QCOMPARE(list.at(1).toMap().value("delay").toInt(), 0);
        QVERIFY(first.value("bluetooth").toBool());
        QVERIFY(first.value("current").toBool());
        QVERIFY(!list.at(1).toMap().value("current").toBool());
    }

    void onlyWiredOutputIsTheSpeaker()
    {
        const QVariantList one = AudioOutputs::parse(dump(hdmi, "alsa_output.hdmi"));
        QCOMPARE(one.size(), 1);
        QCOMPARE(one.at(0).toMap().value("label").toString(), QStringLiteral("Hoparlör"));
        QVERIFY(one.at(0).toMap().value("current").toBool());

        const QVariantList two = AudioOutputs::parse(dump(hdmi + usb, "alsa_output.usb"));
        QCOMPARE(two.at(0).toMap().value("label").toString(), QStringLiteral("Built-in Audio Digital Stereo (HDMI)"));
        QCOMPARE(two.at(1).toMap().value("label").toString(), QStringLiteral("USB Audio"));
    }

    void brokenInput()
    {
        QVERIFY(AudioOutputs::parse(QByteArray()).isEmpty());
        QVERIFY(AudioOutputs::parse("not json").isEmpty());
        // No default yet, as right after PipeWire starts.
        const QVariantList list = AudioOutputs::parse("[" + hdmi.chopped(1) + "]");
        QCOMPARE(list.size(), 1);
        QVERIFY(!list.at(0).toMap().value("current").toBool());
    }

    void codecNames()
    {
        QCOMPARE(AudioOutputs::codecName(QStringLiteral("aptx_hd")), QStringLiteral("aptX HD"));
        QCOMPARE(AudioOutputs::codecName(QStringLiteral("opus_05")), QStringLiteral("OPUS_05"));
        QCOMPARE(AudioOutputs::codecName(QString()), QString());
    }
};

QTEST_GUILESS_MAIN(AudioOutputsTest)
#include "audiooutputs_test.moc"
