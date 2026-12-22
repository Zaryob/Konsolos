// FramePacer: how games at 60/59.73/50 fps are spread over a 75 Hz panel.
// Tested with ±2 ms jitter on frame arrival and ±1.5 ms on the refresh time stamp.
#include "frame_pacer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <random>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAILED: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

namespace {

constexpr double kFrameJitter = 0.002;    // frame arrival ±2 ms
constexpr double kRefreshJitter = 0.0015; // refresh time stamp ±1.5 ms

struct Result {
    std::vector<konsolos::Mix> mixes;
    double refreshPeriod = 0.0;
    double fps = 0.0;
    double hz = 0.0;
};

// Feeds game frames and screen refreshes in order.
Result simulate(double gameFps, double hz, double seconds, bool sharp, unsigned seed)
{
    konsolos::FramePacer pacer;
    pacer.setFrameRate(gameFps);
    pacer.setMode(sharp ? konsolos::FramePacer::Mode::Sharp
                        : konsolos::FramePacer::Mode::Smooth);

    Result result;
    result.fps = gameFps;
    result.hz = hz;

    const double framePeriod = 1.0 / gameFps;
    const double refreshPeriod = 1.0 / hz;

    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> frameDist(-kFrameJitter, kFrameJitter);
    std::uniform_real_distribution<double> refreshDist(-kRefreshJitter, kRefreshJitter);

    int64_t frameIndex = 1;
    int64_t refreshIndex = 1;
    double nextArrival = double(frameIndex) * framePeriod + frameDist(rng);
    double nextRefresh = double(refreshIndex) * refreshPeriod + refreshDist(rng);

    while (nextRefresh < seconds) {
        if (nextArrival <= nextRefresh) {
            pacer.frame(frameIndex, nextArrival);
            ++frameIndex;
            nextArrival = double(frameIndex) * framePeriod + frameDist(rng);
        } else {
            result.mixes.push_back(pacer.refresh(nextRefresh));
            ++refreshIndex;
            nextRefresh = double(refreshIndex) * refreshPeriod + refreshDist(rng);
        }
    }
    result.refreshPeriod = pacer.refreshPeriod();
    return result;
}

// Sharp: every frame lasts 1-2 refreshes, repeated frames come at regular intervals.
bool checkSharp(const Result &r)
{
    const std::size_t first = 90;
    if (r.mixes.size() < first + 120) {
        std::fprintf(stderr, "sharp %.4f->%.1f Hz: too few samples (%zu)\n",
                     r.fps, r.hz, r.mixes.size());
        return false;
    }
    const std::size_t last = r.mixes.size() - 40;

    std::vector<int64_t> seq;
    std::vector<std::size_t> doubles;
    int64_t prev = -1;
    for (std::size_t i = first; i < last; ++i) {
        const konsolos::Mix &m = r.mixes[i];
        if (m.older < 0)
            continue;
        if (m.newer != m.older) {
            std::fprintf(stderr, "sharp %.4f->%.1f Hz: blended (weight %.3f)\n",
                         r.fps, r.hz, double(m.weight));
            return false;
        }
        if (m.older == prev) {
            doubles.push_back(i);
        } else {
            if (prev >= 0 && m.older != prev + 1) {
                std::fprintf(stderr, "sharp %.4f->%.1f Hz: skipped frame %lld -> %lld\n",
                             r.fps, r.hz, (long long)prev, (long long)m.older);
                return false;
            }
            seq.push_back(m.older);
        }
        prev = m.older;
    }
    if (seq.size() < 40 || doubles.size() < 8) {
        std::fprintf(stderr, "sharp %.4f->%.1f Hz: frames %zu, repeats %zu\n",
                     r.fps, r.hz, seq.size(), doubles.size());
        return false;
    }

    std::size_t minGap = SIZE_MAX;
    std::size_t maxGap = 0;
    for (std::size_t i = 1; i < doubles.size(); ++i) {
        const std::size_t gap = doubles[i] - doubles[i - 1];
        minGap = std::min(minGap, gap);
        maxGap = std::max(maxGap, gap);
    }
    if (maxGap - minGap > 2) {
        std::fprintf(stderr, "sharp %.4f->%.1f Hz: repeat interval %zu..%zu\n",
                     r.fps, r.hz, minGap, maxGap);
        return false;
    }
    return true;
}

// Smooth: the total weight of every frame is the same.
bool checkSmooth(const Result &r)
{
    const std::size_t first = 90;
    if (r.mixes.size() < first + 120) {
        std::fprintf(stderr, "smooth %.4f->%.1f Hz: too few samples (%zu)\n",
                     r.fps, r.hz, r.mixes.size());
        return false;
    }
    const std::size_t last = r.mixes.size() - 40;

    std::map<int64_t, double> sum;
    std::vector<int64_t> shown;
    for (std::size_t i = first; i < last; ++i) {
        const konsolos::Mix &m = r.mixes[i];
        if (m.older < 0)
            continue;
        if (m.newer == m.older) {
            sum[m.older] += 1.0;
        } else {
            sum[m.older] += 1.0 - double(m.weight);
            sum[m.newer] += double(m.weight);
            const double steps = double(m.weight) * 64.0;
            if (std::fabs(steps - std::round(steps)) > 1e-3) {
                std::fprintf(stderr, "smooth %.4f->%.1f Hz: weight is not a multiple of 1/64 (%.5f)\n",
                             r.fps, r.hz, double(m.weight));
                return false;
            }
        }
        shown.push_back(m.older);
        if (m.newer != m.older)
            shown.push_back(m.newer);
    }

    std::sort(shown.begin(), shown.end());
    shown.erase(std::unique(shown.begin(), shown.end()), shown.end());
    for (std::size_t i = 1; i < shown.size(); ++i) {
        if (shown[i] != shown[i - 1] + 1) {
            std::fprintf(stderr, "smooth %.4f->%.1f Hz: frame skipped (%lld -> %lld)\n",
                         r.fps, r.hz, (long long)shown[i - 1], (long long)shown[i]);
            return false;
        }
    }

    if (sum.size() < 12) {
        std::fprintf(stderr, "smooth %.4f->%.1f Hz: too few frames (%zu)\n",
                     r.fps, r.hz, sum.size());
        return false;
    }
    auto it = sum.begin();
    for (int i = 0; i < 3; ++i)
        ++it;
    auto end = sum.end();
    for (int i = 0; i < 3; ++i)
        --end;

    double lo = 1e9;
    double hi = 0.0;
    int64_t loFrame = -1;
    int64_t hiFrame = -1;
    for (; it != end; ++it) {
        if (it->second < lo) {
            lo = it->second;
            loFrame = it->first;
        }
        if (it->second > hi) {
            hi = it->second;
            hiFrame = it->first;
        }
    }
    const double mean = 0.5 * (hi + lo);
    if (hi - lo > 0.12 * mean) {
        std::fprintf(stderr,
                     "smooth %.4f->%.1f Hz: total weight %.4f..%.4f "
                     "(difference %.4f, mean %.4f, limit %.4f, frames %lld/%lld)\n",
                     r.fps, r.hz, lo, hi, hi - lo, mean, 0.12 * mean,
                     (long long)loFrame, (long long)hiFrame);
        return false;
    }
    return true;
}

// 60 Hz panel + 60.0988 fps: no constant blending, one frame dropped every ~10 s.
bool checkSixty(const Result &r)
{
    const std::size_t first = 150;
    if (r.mixes.size() < first + 300) {
        std::fprintf(stderr, "sixty %.4f->%.1f Hz: too few samples (%zu)\n",
                     r.fps, r.hz, r.mixes.size());
        return false;
    }
    const std::size_t last = r.mixes.size() - 40;

    std::size_t blends = 0;
    std::vector<int64_t> frames;
    for (std::size_t i = first; i < last; ++i) {
        const konsolos::Mix &m = r.mixes[i];
        if (m.older < 0)
            continue;
        if (m.newer != m.older) {
            ++blends;
            frames.push_back(m.newer);
        }
        frames.push_back(m.older);
    }
    if (blends * 20 > r.mixes.size()) {
        std::fprintf(stderr, "sixty %.4f->%.1f Hz: blended %zu / %zu\n",
                     r.fps, r.hz, blends, r.mixes.size());
        return false;
    }

    std::sort(frames.begin(), frames.end());
    frames.erase(std::unique(frames.begin(), frames.end()), frames.end());
    if (frames.size() < 100) {
        std::fprintf(stderr, "sixty %.4f->%.1f Hz: frames %zu\n",
                     r.fps, r.hz, frames.size());
        return false;
    }
    const int64_t span = frames.back() - frames.front() + 1;
    const int64_t drops = span - int64_t(frames.size());
    if (drops > 8) {
        std::fprintf(stderr, "sixty %.4f->%.1f Hz: dropped frames %lld (frames %zu, span %lld)\n",
                     r.fps, r.hz, (long long)drops, frames.size(), (long long)span);
        return false;
    }
    return true;
}

} // namespace

int main()
{
    const double hz = 75.0;
    const double rates[] = {60.0988, 59.7275, 50.0};
    unsigned seed = 11;
    for (double fps : rates) {
        CHECK(checkSharp(simulate(fps, hz, 60.0, true, seed++)));
        CHECK(checkSmooth(simulate(fps, hz, 60.0, false, seed++)));
    }
    CHECK(checkSixty(simulate(60.0988, 60.0, 60.0, false, seed++)));
    std::printf("pacer_test: ok\n");
    return 0;
}
