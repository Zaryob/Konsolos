// audio_pipeline tests: no Qt, no real time, no sleeping.
#include "audio_pipeline.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAILED: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kInRate = 32040.0;
constexpr double kOutRate = 48000.0;

using Factory = std::unique_ptr<konsolos::Resampler> (*)();

std::unique_ptr<konsolos::Resampler> cubicFactory()
{
    return konsolos::makeCubicResampler();
}

#ifdef KONSOLOS_HAVE_SPEEXDSP
std::unique_ptr<konsolos::Resampler> speexFactory()
{
    return konsolos::makeSpeexResampler();
}
#endif

std::vector<int16_t> sine(double rate, size_t frames, double freq, double amp)
{
    std::vector<int16_t> v(frames * 2);
    for (size_t i = 0; i < frames; ++i) {
        const int16_t s =
            static_cast<int16_t>(std::lround(amp * std::sin(2.0 * kPi * freq * static_cast<double>(i) / rate)));
        v[2 * i] = s;
        v[2 * i + 1] = s;
    }
    return v;
}

bool allZero(const int16_t *p, size_t frames)
{
    for (size_t i = 0; i < frames * 2; ++i)
        if (p[i] != 0)
            return false;
    return true;
}

bool anyNonZero(const int16_t *p, size_t frames)
{
    for (size_t i = 0; i < frames * 2; ++i)
        if (p[i] != 0)
            return true;
    return false;
}

// 1) Accuracy of resampling. `skip`: frames skipped because of the filter delay.
int testResampler(const char *label, Factory make, size_t skip)
{
    const size_t total = 32040;  // 1 s of core sound
    const size_t block = 534;
    const std::vector<int16_t> in = sine(kInRate, total, 1000.0, 10000.0);

    auto rs = make();
    rs->reset();
    std::vector<int16_t> out;
    for (size_t pos = 0; pos < total; pos += block) {
        const size_t n = std::min(block, total - pos);
        rs->process(in.data() + pos * 2, n, kOutRate / kInRate, out);
    }

    const size_t frames = out.size() / 2;
    CHECK(frames > skip + 1000);
    const size_t counted = frames - skip;
    const double expected = 48000.0 - static_cast<double>(skip);
    if (std::fabs(static_cast<double>(counted) - expected) > 240.0) {
        std::fprintf(stderr, "FAILED: %s length %zu (expected %.0f)\n",
                     label, counted, expected);
        return 1;
    }

    int peak = 0;
    for (size_t i = skip; i < frames; ++i) {
        peak = std::max(peak, std::abs(static_cast<int>(out[2 * i])));
        peak = std::max(peak, std::abs(static_cast<int>(out[2 * i + 1])));
    }
    CHECK(peak <= 11000);

    long crossings = 0;
    for (size_t i = skip + 1; i < frames; ++i)
        if (out[2 * (i - 1)] < 0 && out[2 * i] >= 0)
            ++crossings;
    const double freq = static_cast<double>(crossings) * kOutRate / static_cast<double>(counted);
    if (std::fabs(freq - 1000.0) > 10.0) {
        std::fprintf(stderr, "FAILED: %s frequency %.2f Hz\n", label, freq);
        return 1;
    }

    std::printf("resampling %s: %zu frames, %.1f Hz, peak %d\n",
                label, counted, freq, peak);
    return 0;
}

// 2) No seams at block boundaries. If `maxFrames` is 0, all frames are compared.
int testSeams(const char *label, Factory make, size_t skip, size_t maxFrames,
              long maxLenFrames, int tol)
{
    const size_t total = 32040;
    const std::vector<int16_t> in = sine(kInRate, total, 1000.0, 10000.0);
    const double ratio = kOutRate / kInRate;

    std::vector<int16_t> whole;
    auto r1 = make();
    r1->reset();
    r1->process(in.data(), total, ratio, whole);

    std::vector<int16_t> chunks;
    auto r2 = make();
    r2->reset();
    uint32_t seed = 20240815u;
    size_t pos = 0;
    while (pos < total) {
        seed = seed * 1664525u + 1013904223u;
        size_t n = 1 + static_cast<size_t>(seed % 997u);
        n = std::min(n, total - pos);
        r2->process(in.data() + pos * 2, n, ratio, chunks);
        pos += n;
    }

    CHECK(whole.size() >= 20000);
    CHECK(chunks.size() >= 20000);
    const long fw = static_cast<long>(whole.size() / 2);
    const long fc = static_cast<long>(chunks.size() / 2);
    if (std::labs(fw - fc) > maxLenFrames) {
        std::fprintf(stderr, "FAILED: %s length difference %ld > %ld\n",
                     label, std::labs(fw - fc), maxLenFrames);
        return 1;
    }

    size_t last = static_cast<size_t>(std::min(fw, fc));
    if (maxFrames > 0 && maxFrames < last)
        last = maxFrames;
    CHECK(last > skip + 1);
    for (size_t i = skip; i < last; ++i) {
        const int d0 = static_cast<int>(whole[2 * i]) - static_cast<int>(chunks[2 * i]);
        const int d1 = static_cast<int>(whole[2 * i + 1]) - static_cast<int>(chunks[2 * i + 1]);
        CHECK(std::abs(d0) <= tol);
        CHECK(std::abs(d1) <= tol);
    }

    std::printf("seams %s: %ld/%ld frames, %zu frames compared\n",
                label, fw, fc, last - skip);
    return 0;
}

// 3) Convergence of the dynamic rate control.
int runDrc(double deviceRate, const char *label)
{
    const double videoFps = 60.0988;
    const double videoPeriod = 1.0 / videoFps;
    const double samplesPerFrame = 48000.0 / videoFps;
    const double chunk = 256.0;

    konsolos::AudioPipeline pipe(48000.0, 0.064, 0.005);
    pipe.setInputRate(48000.0);

    std::vector<int16_t> frame;
    frame.reserve(4096);
    double acc = 0.0;
    double phase = 0.0;

    auto produce = [&]() {
        acc += samplesPerFrame;
        const size_t n = static_cast<size_t>(acc);
        acc -= static_cast<double>(n);
        frame.clear();
        for (size_t i = 0; i < n; ++i) {
            const int16_t s = static_cast<int16_t>(std::lround(8000.0 * std::sin(phase)));
            phase += 2.0 * kPi * 440.0 / 48000.0;
            if (phase > 2.0 * kPi)
                phase -= 2.0 * kPi;
            frame.push_back(s);
            frame.push_back(s);
        }
        pipe.pushFrame(frame.data(), n);
    };

    double tProd = 0.0;
    double tCons = 0.0;
    const double tWarm = 5.0;
    const double tEnd = 600.0;
    double primedAt = -1.0;
    double warmFillMin = 1.0;
    double warmFillMax = 0.0;
    double warmFillSum = 0.0;
    uint64_t warmFillCount = 0;
    std::vector<int16_t> out(256 * 2);

    // The consumer pulls for the first time at t=0; the producer fills the buffer only after that.
    pipe.pull(out.data(), 256);
    tCons += chunk / deviceRate;

    while (tProd < tEnd || tCons < tEnd) {
        if (tCons >= tEnd || (tProd < tEnd && tProd <= tCons)) {
            if (tProd >= tWarm) {
                const double f = pipe.fill();
                CHECK(f >= 0.3 && f <= 0.7);
                warmFillMin = std::min(warmFillMin, f);
                warmFillMax = std::max(warmFillMax, f);
                warmFillSum += f;
                ++warmFillCount;
            }
            produce();
            if (primedAt < 0.0 && pipe.primed())
                primedAt = tProd;
            tProd += videoPeriod;
        } else {
            pipe.pull(out.data(), 256);
            tCons += chunk / deviceRate;
        }
    }

    CHECK(primedAt >= 0.0);
    CHECK(primedAt <= 0.2);
    CHECK(warmFillCount > 0);

    const double warmFillAvg = warmFillSum / static_cast<double>(warmFillCount);
    const konsolos::AudioStats st = pipe.takeStats();
    std::printf("DRC %s (%.0f Hz): doluluk %.3f/%.3f/%.3f, oran %.5f..%.5f, "
                "underruns %llu, overruns %llu\n",
                label, deviceRate, warmFillMin, warmFillAvg, warmFillMax,
                st.ratioMin, st.ratioMax,
                static_cast<unsigned long long>(st.underrunEvents),
                static_cast<unsigned long long>(st.overrunFrames));

    CHECK(st.underrunEvents == 0);
    CHECK(st.underrunFrames == 0);
    CHECK(st.overrunFrames == 0);
    return 0;
}

// 4) Mute and flush.
int testMuteFlush()
{
    konsolos::AudioPipeline pipe(48000.0, 0.064, 0.005);
    pipe.setInputRate(48000.0);
    const std::vector<int16_t> in = sine(48000.0, 4000, 440.0, 8000.0);
    int16_t out[256 * 2];

    pipe.pull(out, 256);  // the consumer starts; the pipeline is not ready yet
    CHECK(pipe.consumerStarted());
    CHECK(allZero(out, 256));

    pipe.pushFrame(in.data(), 4000);
    CHECK(pipe.primed());
    pipe.pull(out, 256);
    CHECK(anyNonZero(out, 256));

    pipe.setMuted(true);
    pipe.pull(out, 256);
    CHECK(allZero(out, 256));

    pipe.flush();
    pipe.pull(out, 256);  // the consumer does the clearing here
    CHECK(allZero(out, 256));
    CHECK(pipe.fill() == 0.0);
    CHECK(!pipe.primed());
    CHECK(pipe.consumerStarted());  // flush does not reset the consumer's state

    pipe.setMuted(false);
    pipe.takeStats();

    while (!pipe.primed()) {
        pipe.pushFrame(in.data(), 1000);
        if (pipe.primed())
            break;
        pipe.pull(out, 256);
        CHECK(allZero(out, 256));
    }
    CHECK(pipe.primed());

    pipe.pull(out, 256);
    CHECK(anyNonZero(out, 256));

    const konsolos::AudioStats st = pipe.takeStats();
    CHECK(st.underrunEvents == 0);
    CHECK(st.underrunFrames == 0);
    return 0;
}

// 5) Before the consumer starts, the producer fills no buffer and writes no statistics.
int testConsumerGate()
{
    konsolos::AudioPipeline pipe(48000.0, 0.064, 0.005);
    pipe.setInputRate(48000.0);
    const std::vector<int16_t> in = sine(48000.0, 100, 440.0, 8000.0);
    int16_t out[256 * 2];

    CHECK(!pipe.consumerStarted());

    // Pushing beyond the capacity: without the guard this would count as an overrun.
    for (int i = 0; i < 100; ++i)
        pipe.pushFrame(in.data(), 100);
    CHECK(!pipe.consumerStarted());
    CHECK(pipe.fill() == 0.0);
    CHECK(!pipe.primed());

    const konsolos::AudioStats pre = pipe.takeStats();
    CHECK(pre.overrunFrames == 0);
    CHECK(pre.underrunEvents == 0);
    CHECK(pre.underrunFrames == 0);

    pipe.pull(out, 256);
    CHECK(pipe.consumerStarted());
    CHECK(allZero(out, 256));

    pipe.pushFrame(in.data(), 100);
    CHECK(pipe.fill() > 0.0);
    return 0;
}

} // namespace

int main()
{
    std::printf("default resampler: %s\n", konsolos::defaultResamplerName());

    if (testResampler("cubic", &cubicFactory, 0))
        return 1;
    if (testSeams("cubic", &cubicFactory, 0, 10000, 2, 2))
        return 1;
#ifdef KONSOLOS_HAVE_SPEEXDSP
    if (testResampler("speexdsp", &speexFactory, 256))
        return 1;
    if (testSeams("speexdsp", &speexFactory, 256, 0, 64, 4))
        return 1;
#endif
    if (runDrc(48048.0, "fast device"))
        return 1;
    if (runDrc(47952.0, "slow device"))
        return 1;
    if (testMuteFlush())
        return 1;
    if (testConsumerGate())
        return 1;

    std::printf("audio_test: ok\n");
    return 0;
}
