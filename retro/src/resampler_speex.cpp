#include "audio_pipeline.h"

#ifdef KONSOLOS_HAVE_SPEEXDSP

#include <speex/speex_resampler.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace konsolos {

namespace {

// Stereo speexdsp resampler. Nominal rates stay fixed; the dynamic ratio is
// tracked fractionally through set_rate_frac.
class SpeexResampler final : public Resampler {
public:
    explicit SpeexResampler(int quality)
        : m_quality(quality < 0 ? 0 : (quality > 10 ? 10 : quality))
    {
    }

    ~SpeexResampler() override { destroy(); }

    void setRates(double inRate, double outRate) override
    {
        if (!(inRate > 0.0) || !(outRate > 0.0))
            return;
        if (!std::isfinite(inRate) || !std::isfinite(outRate))
            return;
        const unsigned in = static_cast<unsigned>(std::lround(inRate));
        const unsigned out = static_cast<unsigned>(std::lround(outRate));
        if (in == 0 || out == 0)
            return;
        if (m_state && in == m_inNominal && out == m_outNominal)
            return;
        create(in, out);
    }

    void reset() override
    {
        if (!m_state)
            return;
        speex_resampler_reset_mem(m_state);
        speex_resampler_skip_zeros(m_state);
    }

    void process(const int16_t *in, size_t inFrames, double ratio,
                 std::vector<int16_t> &out) override
    {
        if (!in || inFrames == 0)
            return;
        if (!(ratio > 0.0) || !std::isfinite(ratio))
            ratio = 1.0;

        if (!m_state)
            createFromRatio(ratio);
        if (!m_state)
            return;
        setFractional(ratio);

        size_t done = 0;
        while (done < inFrames) {
            const size_t left = inFrames - done;
            const size_t chunk = std::min<size_t>(left, 65536);
            const size_t cap = static_cast<size_t>(
                                   std::ceil(static_cast<double>(chunk) * ratio)) + 64;
            const size_t base = out.size();
            out.resize(base + cap * 2);

            spx_uint32_t inLen = static_cast<spx_uint32_t>(chunk);
            spx_uint32_t outLen = static_cast<spx_uint32_t>(cap);
            const int err = speex_resampler_process_interleaved_int(
                m_state, reinterpret_cast<const spx_int16_t *>(in + done * 2), &inLen,
                reinterpret_cast<spx_int16_t *>(out.data() + base), &outLen);
            if (err != RESAMPLER_ERR_SUCCESS) {
                out.resize(base);
                break;
            }
            out.resize(base + static_cast<size_t>(outLen) * 2);
            if (inLen == 0)
                break;
            done += static_cast<size_t>(inLen);
        }
    }

private:
    void destroy()
    {
        if (m_state) {
            speex_resampler_destroy(m_state);
            m_state = nullptr;
        }
        m_inNominal = 0;
        m_outNominal = 0;
        m_lastNum = 0;
    }

    void create(unsigned inRate, unsigned outRate)
    {
        destroy();
        int err = RESAMPLER_ERR_SUCCESS;
        SpeexResamplerState *st = speex_resampler_init(2, inRate, outRate, m_quality, &err);
        if (!st || err != RESAMPLER_ERR_SUCCESS)
            return;
        m_state = st;
        m_inNominal = inRate;
        m_outNominal = outRate;
    }

    void createFromRatio(double ratio)
    {
        const unsigned outRate = 48000u;
        unsigned inRate =
            static_cast<unsigned>(std::lround(static_cast<double>(outRate) / ratio));
        if (inRate == 0)
            inRate = 1;
        create(inRate, outRate);
    }

    void setFractional(double ratio)
    {
        if (m_inNominal == 0 || m_outNominal == 0)
            return;
        // speexdsp 1.2.1 crashes (BUS) with large ratio denominators
        // (tested: 480000 and above), so keep den = output rate.
        const spx_uint32_t den = static_cast<spx_uint32_t>(m_outNominal);
        long long num = std::llround(static_cast<double>(den) / ratio);
        if (num < 1)
            num = 1;
        if (num > 4000000000LL)
            return;
        const spx_uint32_t n = static_cast<spx_uint32_t>(num);
        if (n == m_lastNum)
            return;
        if (speex_resampler_set_rate_frac(m_state, n, den, m_inNominal, m_outNominal)
            == RESAMPLER_ERR_SUCCESS)
            m_lastNum = n;
    }

    int m_quality = 4;
    SpeexResamplerState *m_state = nullptr;
    unsigned m_inNominal = 0;
    unsigned m_outNominal = 0;
    spx_uint32_t m_lastNum = 0;
};

} // namespace

std::unique_ptr<Resampler> makeSpeexResampler(int quality)
{
    return std::unique_ptr<Resampler>(new SpeexResampler(quality));
}

} // namespace konsolos

#endif // KONSOLOS_HAVE_SPEEXDSP
