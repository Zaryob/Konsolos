#include "frame_pacer.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace konsolos {

void FramePacer::setFrameRate(double fps)
{
    if (fps > 0.0)
        m_framePeriod = 1.0 / fps;
}

void FramePacer::reset()
{
    m_frames.clear();
    m_haveFrame = false;
    m_resetPending = true;
}

void FramePacer::frame(int64_t number, double arrival)
{
    if (m_haveFrame && !m_frames.empty() && number <= m_frames.back().number)
        return;  // old or repeated frame

    if (!m_haveFrame || m_frames.empty() || arrival < m_lastArrival
        || arrival - m_lastArrival > 3.0 * m_framePeriod) {
        // Pause, fast forward or a long gap: forget the history.
        m_frames.clear();
        m_resetPending = true;
    }

    double nominal = arrival;
    if (!m_frames.empty()) {
        nominal = m_frames.back().nominal + m_framePeriod;
        nominal += kGain * (arrival - nominal);
    }
    m_frames.push_back({number, nominal});
    while (m_frames.size() > kFrameHistory)
        m_frames.pop_front();

    m_haveFrame = true;
    m_lastArrival = arrival;
    m_newest = number;
}

// The refresh time stamp jitters by ±1.5 ms. A small PLL estimates the real vertical
// sync: advance on the grid and move a small share towards the measured time.
double FramePacer::filterRefresh(double time)
{
    const double period = m_refreshPeriod > 0.0 ? m_refreshPeriod : 1.0 / 60.0;
    if (!m_pllValid) {
        m_pllValid = true;
        m_pllTime = time;
        m_steps = 1.0;
        return time;
    }

    const double delta = time - m_pllTime;
    if (std::fabs(delta) > kMaxJumpPeriods * period) {
        // A window skip or a long pause: reset the phase.
        m_pllTime = time;
        m_steps = 1.0;
        return time;
    }

    // Missed refreshes count too; the position advances with them.
    m_steps = std::max(1.0, std::round(delta / period));
    const double predicted = m_pllTime + m_steps * period;
    m_pllTime = predicted + kPhaseGain * (time - predicted);
    return m_pllTime;
}

// Refresh period: the average of the last intervals. In consecutive intervals the
// measurement jitter cancels out, while a median would carry some of it.
void FramePacer::updateRefreshPeriod(double time)
{
    if (m_haveRefresh) {
        const double d = time - m_prevRefresh;
        // Outliers (missed refreshes, long pauses) are not counted.
        const bool accept = d > 0.002 && d < 0.100
            && (m_intervals.size() < 8 || (d > 0.5 * m_refreshPeriod && d < 1.5 * m_refreshPeriod));
        if (accept) {
            m_intervals.push_back(d);
            m_intervalSum += d;
            while (m_intervals.size() > kIntervalHistory) {
                m_intervalSum -= m_intervals.front();
                m_intervals.pop_front();
            }
            m_refreshPeriod = m_intervalSum / double(m_intervals.size());
        }
    }
    m_prevRefresh = time;
    m_haveRefresh = true;
}

bool FramePacer::nearMultiple() const
{
    if (m_refreshPeriod <= 0.0 || m_framePeriod <= 0.0)
        return false;
    const double ratio = m_framePeriod / m_refreshPeriod;  // refreshes per frame
    const double k = std::max(1.0, std::floor(ratio + 0.5));
    return std::fabs(ratio - k) <= 0.005 * k;
}

Mix FramePacer::single(int64_t number) const
{
    number = std::clamp(number, m_frames.front().number, m_frames.back().number);
    return Mix{number, number, 1.0f};
}

// The game's place on the screen is a continuous number in frames (m_pos). It advances
// by a fixed step on every refresh and follows the measured time only with small
// corrections, so measurement jitter does not reach the picture.
Mix FramePacer::refresh(double time)
{
    const double now = filterRefresh(time);
    updateRefreshPeriod(time);

    if (m_frames.empty())
        return Mix{};

    const double step = m_refreshPeriod / m_framePeriod;   // frames per refresh
    // The window is shifted back by one frame: only frames that have arrived are used.
    const double start = now - (m_framePeriod + kMargin);
    const auto &last = m_frames.back();
    const double target = double(last.number) + (start - last.nominal) / m_framePeriod;

    if (m_resetPending) {
        m_resetPending = false;
        m_pos = target;
        return single(m_newest);
    }

    m_pos += m_steps * step;
    const double error = target - m_pos;
    if (std::fabs(error) > 1.5)
        m_pos = target;
    else
        m_pos += kPosGain * error;

    const double end = m_pos + step;
    if (m_mode == Mode::Sharp || nearMultiple())
        return single(int64_t(std::floor(m_pos + 0.5 * step)));

    // The share of the frame at the end of the window; the rest belongs to the one before.
    const int64_t newer = int64_t(std::floor(end));
    const double share = std::min(1.0, (end - double(newer)) / step);
    const float weight = float(std::lround(share * kWeightSteps)) / float(kWeightSteps);
    if (weight < kMinShare)
        return single(newer - 1);
    if (weight > 1.0f - kMinShare)
        return single(newer);
    if (newer - 1 < m_frames.front().number || newer > m_frames.back().number)
        return single(newer);
    return Mix{newer - 1, newer, weight};
}

} // namespace konsolos
