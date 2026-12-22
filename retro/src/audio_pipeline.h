// konsolos-retro: sound pipeline without Qt.
// SPSC ring buffer, resampling and dynamic rate control.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace konsolos {

// Lock-free stereo int16 ring buffer for one producer and one consumer.
class AudioRing {
public:
    explicit AudioRing(size_t capacityFrames);

    size_t write(const int16_t *frames, size_t count);  // frames written
    size_t read(int16_t *frames, size_t count);         // frames read
    size_t available() const;                           // frames that can be read
    size_t capacity() const { return m_capacity; }

    // Call only while the consumer is not reading; for the pipeline use AudioPipeline::flush.
    void clear();

private:
    size_t m_capacity = 0;
    std::vector<int16_t> m_buf;  // 2 samples per frame
    std::atomic<size_t> m_write{0};
    std::atomic<size_t> m_read{0};
};

// Resampler interface: speexdsp if available, otherwise the built-in cubic one.
class Resampler {
public:
    virtual ~Resampler() = default;
    // Nominal input and output rates; the state is set up on the first call.
    virtual void setRates(double, double) {}
    // Converts `inFrames` stereo frames by `ratio` (output/input) and appends them to `out`.
    virtual void process(const int16_t *in, size_t inFrames, double ratio,
                         std::vector<int16_t> &out) = 0;
    virtual void reset() = 0;
};

std::unique_ptr<Resampler> makeCubicResampler();
#ifdef KONSOLOS_HAVE_SPEEXDSP
std::unique_ptr<Resampler> makeSpeexResampler(int quality = 4);
#endif
std::unique_ptr<Resampler> makeDefaultResampler();
const char *defaultResamplerName();

struct AudioStats {
    uint64_t underrunFrames = 0, underrunEvents = 0, overrunFrames = 0;
    double fillMin = 1.0, fillMax = 0.0, fillAvg = 0.0;
    double ratioMin = 0, ratioMax = 0;
};

class AudioPipeline {
public:
    AudioPipeline(double outRate = 48000.0, double latencySeconds = 0.064, double d = 0.005);

    void setInputRate(double inRate);   // the core's rate; resets the resampler
    void pushFrame(const int16_t *coreFrames, size_t count);  // producer: once per frame
    void pull(int16_t *out, size_t count);                    // consumer: always `count` frames
    void setMuted(bool muted);          // any thread
    void flush();                       // any thread; the consumer does the clearing
    double fill() const;                // 0..1
    bool primed() const;
    bool consumerStarted() const;       // whether the consumer has pulled at least once
    AudioStats takeStats();             // any thread; resets the window
    double outRate() const { return m_outRate; }

private:
    void updateStats(double fillNow, double ratio, size_t dropped);

    double m_outRate = 48000.0;
    double m_inRate = 48000.0;
    double m_d = 0.005;

    AudioRing m_ring;
    std::unique_ptr<Resampler> m_resampler;
    std::vector<int16_t> m_scratch;

    std::atomic<bool> m_muted{false};
    std::atomic<bool> m_flushRequested{false};
    std::atomic<bool> m_primed{false};
    std::atomic<bool> m_consumerStarted{false};

    mutable std::mutex m_statsLock;
    AudioStats m_stats;
    double m_fillSum = 0.0;
    uint64_t m_fillSamples = 0;
    bool m_haveRatio = false;
};

} // namespace konsolos
