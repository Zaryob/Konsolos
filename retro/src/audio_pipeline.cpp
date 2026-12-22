#include "audio_pipeline.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace konsolos {

namespace {

size_t ringFrames(double outRate, double latencySeconds)
{
    double f = 2.0 * latencySeconds * outRate;
    if (!(f >= 256.0) || !std::isfinite(f))
        f = 256.0;
    return static_cast<size_t>(std::lround(f));
}

// Four-point Hermite (Catmull-Rom); phase and history survive block boundaries.
class CubicResampler final : public Resampler {
public:
    CubicResampler()
    {
        m_buf.assign(6, 0);
        m_buf.reserve(8200);
    }

    void reset() override
    {
        m_buf.assign(6, 0);
        m_pos = 3.0;
    }

    void process(const int16_t *in, size_t inFrames, double ratio,
                 std::vector<int16_t> &out) override
    {
        if (!in || inFrames == 0)
            return;
        if (!(ratio > 0.0) || !std::isfinite(ratio))
            ratio = 1.0;

        const size_t base = m_buf.size() / 2;
        m_buf.resize((base + inFrames) * 2);
        std::memcpy(m_buf.data() + base * 2, in, inFrames * 2 * sizeof(int16_t));

        const size_t n = base + inFrames;
        const double limit = static_cast<double>(n) - 2.0;
        const double step = 1.0 / ratio;

        while (m_pos < limit) {
            const size_t i = static_cast<size_t>(m_pos);
            const double t = m_pos - static_cast<double>(i);
            const int16_t *p = m_buf.data() + (i - 1) * 2;
            out.push_back(interp(p[0], p[2], p[4], p[6], t));
            out.push_back(interp(p[1], p[3], p[5], p[7], t));
            m_pos += step;
        }

        size_t keep = m_pos > 1.0 ? static_cast<size_t>(m_pos) - 1 : 0;
        if (keep > n)
            keep = n;
        if (keep > 0) {
            m_buf.erase(m_buf.begin(), m_buf.begin() + static_cast<std::ptrdiff_t>(keep * 2));
            m_pos -= static_cast<double>(keep);
        }
    }

private:
    static int16_t interp(double xm1, double x0, double x1, double x2, double t)
    {
        const double t2 = t * t;
        const double t3 = t2 * t;
        const double h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
        const double h10 = t3 - 2.0 * t2 + t;
        const double h01 = -2.0 * t3 + 3.0 * t2;
        const double h11 = t3 - t2;
        const double m0 = 0.5 * (x1 - xm1);
        const double m1 = 0.5 * (x2 - x0);
        double y = h00 * x0 + h10 * m0 + h01 * x1 + h11 * m1;
        if (y > 32767.0)
            y = 32767.0;
        if (y < -32768.0)
            y = -32768.0;
        return static_cast<int16_t>(std::lround(y));
    }

    std::vector<int16_t> m_buf;  // stereo, 2 samples per frame
    double m_pos = 3.0;          // next output position, in frames
};

} // namespace

std::unique_ptr<Resampler> makeCubicResampler()
{
    return std::unique_ptr<Resampler>(new CubicResampler());
}

std::unique_ptr<Resampler> makeDefaultResampler()
{
#ifdef KONSOLOS_HAVE_SPEEXDSP
    return makeSpeexResampler(4);
#else
    return makeCubicResampler();
#endif
}

const char *defaultResamplerName()
{
#ifdef KONSOLOS_HAVE_SPEEXDSP
    return "speexdsp";
#else
    return "cubic";
#endif
}

// ---------------------------------------------------------------- AudioRing

AudioRing::AudioRing(size_t capacityFrames)
    : m_capacity(capacityFrames < 2 ? 2 : capacityFrames)
    , m_buf(m_capacity * 2, 0)
{
}

void AudioRing::clear()
{
    m_read.store(m_write.load(std::memory_order_acquire), std::memory_order_release);
}

size_t AudioRing::available() const
{
    const size_t w = m_write.load(std::memory_order_acquire);
    const size_t r = m_read.load(std::memory_order_acquire);
    const size_t used = w - r;
    return used > m_capacity ? m_capacity : used;
}

size_t AudioRing::write(const int16_t *frames, size_t count)
{
    if (!frames || count == 0)
        return 0;
    const size_t w = m_write.load(std::memory_order_relaxed);
    const size_t r = m_read.load(std::memory_order_acquire);
    const size_t used = w - r;
    if (used >= m_capacity)
        return 0;

    size_t n = std::min(count, m_capacity - used);
    const size_t start = w % m_capacity;
    const size_t first = std::min(n, m_capacity - start);
    std::memcpy(m_buf.data() + start * 2, frames, first * 2 * sizeof(int16_t));
    if (n > first)
        std::memcpy(m_buf.data(), frames + first * 2, (n - first) * 2 * sizeof(int16_t));
    m_write.store(w + n, std::memory_order_release);
    return n;
}

size_t AudioRing::read(int16_t *frames, size_t count)
{
    if (!frames || count == 0)
        return 0;
    const size_t r = m_read.load(std::memory_order_relaxed);
    const size_t w = m_write.load(std::memory_order_acquire);
    size_t avail = w - r;
    if (avail > m_capacity)
        avail = m_capacity;
    if (avail == 0)
        return 0;

    const size_t n = std::min(count, avail);
    const size_t start = r % m_capacity;
    const size_t first = std::min(n, m_capacity - start);
    std::memcpy(frames, m_buf.data() + start * 2, first * 2 * sizeof(int16_t));
    if (n > first)
        std::memcpy(frames + first * 2, m_buf.data(), (n - first) * 2 * sizeof(int16_t));
    m_read.store(r + n, std::memory_order_release);
    return n;
}

// ------------------------------------------------------------ AudioPipeline

AudioPipeline::AudioPipeline(double outRate, double latencySeconds, double d)
    : m_outRate(outRate > 0.0 ? outRate : 48000.0)
    , m_inRate(m_outRate)
    , m_d(d > 0.0 ? d : 0.005)
    , m_ring(ringFrames(m_outRate, latencySeconds))
    , m_resampler(makeDefaultResampler())
{
    m_scratch.reserve(16384);
}

void AudioPipeline::setInputRate(double inRate)
{
    if (!(inRate > 0.0) || !std::isfinite(inRate))
        return;
    m_inRate = inRate;
    if (m_resampler) {
        m_resampler->setRates(inRate, m_outRate);
        m_resampler->reset();
    }
}

double AudioPipeline::fill() const
{
    const size_t cap = m_ring.capacity();
    if (cap == 0)
        return 0.0;
    return static_cast<double>(m_ring.available()) / static_cast<double>(cap);
}

bool AudioPipeline::primed() const
{
    return m_primed.load(std::memory_order_acquire);
}

bool AudioPipeline::consumerStarted() const
{
    return m_consumerStarted.load(std::memory_order_acquire);
}

void AudioPipeline::setMuted(bool muted)
{
    m_muted.store(muted, std::memory_order_release);
}

void AudioPipeline::flush()
{
    m_flushRequested.store(true, std::memory_order_release);
}

void AudioPipeline::updateStats(double fillNow, double ratio, size_t dropped)
{
    std::lock_guard<std::mutex> lk(m_statsLock);
    if (fillNow < m_stats.fillMin)
        m_stats.fillMin = fillNow;
    if (fillNow > m_stats.fillMax)
        m_stats.fillMax = fillNow;
    m_fillSum += fillNow;
    ++m_fillSamples;
    if (!m_haveRatio) {
        m_stats.ratioMin = ratio;
        m_stats.ratioMax = ratio;
        m_haveRatio = true;
    } else {
        if (ratio < m_stats.ratioMin)
            m_stats.ratioMin = ratio;
        if (ratio > m_stats.ratioMax)
            m_stats.ratioMax = ratio;
    }
    m_stats.overrunFrames += dropped;
}

void AudioPipeline::pushFrame(const int16_t *coreFrames, size_t count)
{
    if (!coreFrames || count == 0)
        return;
    if (!m_consumerStarted.load(std::memory_order_acquire))  // the consumer is not pulling yet
        return;
    if (m_muted.load(std::memory_order_acquire))         // muted: drop the samples
        return;
    if (m_flushRequested.load(std::memory_order_acquire)) // waiting to be cleared
        return;

    const double cap = static_cast<double>(m_ring.capacity());
    const double fillNow = cap > 0.0 ? static_cast<double>(m_ring.available()) / cap : 0.0;
    const double base = m_inRate > 0.0 ? m_outRate / m_inRate : 1.0;
    double ratio = base * (1.0 + m_d * (1.0 - 2.0 * fillNow));
    const double lo = base * (1.0 - m_d);
    const double hi = base * (1.0 + m_d);
    if (ratio < lo)
        ratio = lo;
    if (ratio > hi)
        ratio = hi;

    m_scratch.clear();
    m_resampler->process(coreFrames, count, ratio, m_scratch);

    const size_t produced = m_scratch.size() / 2;
    const size_t wrote = m_ring.write(m_scratch.data(), produced);

    if (!m_primed.load(std::memory_order_relaxed)
        && m_ring.available() * 2 >= m_ring.capacity())
        m_primed.store(true, std::memory_order_release);

    updateStats(fillNow, ratio, produced - wrote);
}

void AudioPipeline::pull(int16_t *out, size_t count)
{
    if (!out || count == 0)
        return;

    // The first pull starts the consumer; the producer fills the buffer only after that.
    m_consumerStarted.store(true, std::memory_order_release);

    if (m_flushRequested.exchange(false, std::memory_order_acq_rel)) {
        m_ring.clear();
        m_primed.store(false, std::memory_order_release);
    }

    if (m_muted.load(std::memory_order_acquire)
        || !m_primed.load(std::memory_order_acquire)) {
        std::memset(out, 0, count * 2 * sizeof(int16_t));
        return;
    }

    const size_t got = m_ring.read(out, count);
    if (got < count) {
        std::memset(out + got * 2, 0, (count - got) * 2 * sizeof(int16_t));
        std::lock_guard<std::mutex> lk(m_statsLock);
        m_stats.underrunFrames += static_cast<uint64_t>(count - got);
        ++m_stats.underrunEvents;
    }
}

AudioStats AudioPipeline::takeStats()
{
    std::lock_guard<std::mutex> lk(m_statsLock);
    AudioStats s = m_stats;
    if (m_fillSamples > 0)
        s.fillAvg = m_fillSum / static_cast<double>(m_fillSamples);
    else
        s.fillAvg = 0.0;
    m_stats = AudioStats{};
    m_fillSum = 0.0;
    m_fillSamples = 0;
    m_haveRatio = false;
    return s;
}

} // namespace konsolos
