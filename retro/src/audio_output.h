// konsolos-retro: the device side (consumer) of the sound pipeline.
// Real output with QAudioSink, or a thread with a null output.
#pragma once

#include <QObject>
#include <QString>
#include <atomic>
#include <thread>

#include "audio_pipeline.h"

class QAudioSink;
class QIODevice;

class AudioOutput : public QObject {
    Q_OBJECT
public:
    explicit AudioOutput(konsolos::AudioPipeline &pipe, QObject *parent = nullptr);
    ~AudioOutput() override;

    bool start();
    void stop();
    QString backendName() const;

private:
    void startNull();
    void runNull();

    konsolos::AudioPipeline &m_pipe;
    QString m_backend;
    QAudioSink *m_sink = nullptr;
    QIODevice *m_device = nullptr;
    std::thread m_nullThread;
    std::atomic<bool> m_nullRunning{false};
};
