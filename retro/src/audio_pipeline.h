// konsolos-retro: Qt'den bağımsız ses hattı.
// SPSC halka tampon, yeniden örnekleme ve dinamik hız denetimi.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace konsolos {

// Tek üretici / tek tüketici, kilitsiz stereo int16 halka tampon.
class AudioRing {
public:
    explicit AudioRing(size_t capacityFrames);

    size_t write(const int16_t *frames, size_t count);  // yazılan kare
    size_t read(int16_t *frames, size_t count);         // okunan kare
    size_t available() const;                           // okunabilir kare
    size_t capacity() const { return m_capacity; }

    // Yalnızca tüketici okumuyorken çağrılmalı; hat için AudioPipeline::flush kullanın.
    void clear();

private:
    size_t m_capacity = 0;
    std::vector<int16_t> m_buf;  // kare başına 2 örnek
    std::atomic<size_t> m_write{0};
    std::atomic<size_t> m_read{0};
};

// Yeniden örnekleyici arayüzü: speexdsp varsa o, yoksa yerleşik kübik.
class Resampler {
public:
    virtual ~Resampler() = default;
    // Giriş/çıkış nominal hızları; durum ilk çağrıda kurulur.
    virtual void setRates(double, double) {}
    // `inFrames` stereo kareyi `ratio` (çıkış/giriş) ile çevirir, `out`a ekler.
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

    void setInputRate(double inRate);   // çekirdek hızı; yeniden örnekleyiciyi sıfırlar
    void pushFrame(const int16_t *coreFrames, size_t count);  // üretici: kare başına bir kez
    void pull(int16_t *out, size_t count);                    // tüketici: her zaman `count` kare
    void setMuted(bool muted);          // her iş parçacığı
    void flush();                       // her iş parçacığı; temizliği tüketici yapar
    double fill() const;                // 0..1
    bool primed() const;
    bool consumerStarted() const;       // tüketici en az bir kez pull etti mi
    AudioStats takeStats();             // her iş parçacığı; pencereyi sıfırlar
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
