#include "audio_output.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QIODevice>
#include <QMediaDevices>

#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

namespace {

// The device QAudioSink pulls from: reads the pipeline and always returns full data.
class PipeDevice : public QIODevice {
public:
    explicit PipeDevice(konsolos::AudioPipeline &pipe, QObject *parent = nullptr)
        : QIODevice(parent), m_pipe(pipe) {}

    bool isSequential() const override { return true; }

    qint64 bytesAvailable() const override
    {
        return QIODevice::bytesAvailable() + (qint64(1) << 20);
    }

protected:
    qint64 readData(char *data, qint64 maxlen) override
    {
        const qint64 frames = maxlen / 4;
        if (frames <= 0)
            return 0;
        m_pipe.pull(reinterpret_cast<int16_t *>(data), size_t(frames));
        return frames * 4;
    }

    qint64 writeData(const char *, qint64) override { return -1; }

private:
    konsolos::AudioPipeline &m_pipe;
};

} // namespace

AudioOutput::AudioOutput(konsolos::AudioPipeline &pipe, QObject *parent)
    : QObject(parent), m_pipe(pipe)
{
}

AudioOutput::~AudioOutput()
{
    stop();
}

QString AudioOutput::backendName() const
{
    return m_backend;
}

bool AudioOutput::start()
{
    stop();

    if (qgetenv("KONSOLOS_AUDIO").trimmed().toLower() == "null") {
        startNull();
        return true;
    }

    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    QAudioFormat fmt;
    fmt.setSampleRate(48000);
    fmt.setChannelCount(2);
    fmt.setSampleFormat(QAudioFormat::Int16);

    if (device.isNull()) {
        std::fprintf(stderr, "konsolos-retro: no default sound device, switching to the null output\n");
        startNull();
        return true;
    }
    if (!device.isFormatSupported(fmt)) {
        std::fprintf(stderr,
                     "konsolos-retro: the sound device does not support 48000 Hz stereo int16, "
                     "switching to the null output\n");
        startNull();
        return true;
    }

    auto *dev = new PipeDevice(m_pipe, this);
    if (!dev->open(QIODevice::ReadOnly)) {
        std::fprintf(stderr, "konsolos-retro: could not open the sound device, switching to the null output\n");
        delete dev;
        startNull();
        return true;
    }
    m_device = dev;

    m_sink = new QAudioSink(device, fmt, this);
    m_sink->setBufferSize(48000 * 20 / 1000 * 4);  // 20 ms
    connect(m_sink, &QAudioSink::stateChanged, this, [this](QAudio::State state) {
        if (state == QAudio::StoppedState && m_sink && m_sink->error() != QAudio::NoError)
            std::fprintf(stderr, "konsolos-retro: sound error: %d\n", int(m_sink->error()));
    });
    m_sink->start(m_device);
    std::fprintf(stderr, "konsolos-retro: ses tamponu %lld bayt\n",
                 static_cast<long long>(m_sink->bufferSize()));
    m_backend = QStringLiteral("qt");
    return true;
}

void AudioOutput::stop()
{
    if (m_sink) {
        m_sink->stop();
        delete m_sink;
        m_sink = nullptr;
    }
    if (m_device) {
        m_device->close();
        delete m_device;
        m_device = nullptr;
    }
    m_nullRunning = false;
    if (m_nullThread.joinable())
        m_nullThread.join();
    m_backend.clear();
}

void AudioOutput::startNull()
{
    m_nullRunning = true;
    m_nullThread = std::thread([this] { runNull(); });
    m_backend = QStringLiteral("null");
    std::fprintf(stderr, "konsolos-retro: null sound output\n");
}

void AudioOutput::runNull()
{
    using clock = std::chrono::steady_clock;
    constexpr size_t kFrames = 256;
    const auto period = std::chrono::duration_cast<clock::duration>(
        std::chrono::duration<double>(double(kFrames) / 48000.0));
    std::vector<int16_t> buf(kFrames * 2);
    auto next = clock::now();
    while (m_nullRunning.load(std::memory_order_relaxed)) {
        m_pipe.pull(buf.data(), kFrames);
        next += period;
        std::this_thread::sleep_until(next);
        const auto now = clock::now();
        if (now - next > std::chrono::seconds(1))
            next = now;  // recover after being suspended
    }
}
