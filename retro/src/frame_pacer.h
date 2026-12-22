// Frame pacer: spreads the game's frames over the screen's refresh rate.
// Independent of Qt; used only from the render thread.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>

namespace konsolos {

// The pair of frames to show. weight is the share of newer.
// If older == newer a single frame is drawn. If older < 0 there is nothing to show.
struct Mix {
    int64_t older = -1;
    int64_t newer = -1;
    float weight = 1.0f;
};

class FramePacer {
public:
    enum class Mode { Smooth, Sharp };

    void setFrameRate(double fps);
    void setMode(Mode mode) { m_mode = mode; }
    Mode mode() const { return m_mode; }

    // After a pause, fast forward or a skip: the newest frame is shown.
    void reset();

    // A frame from the emulation side; arrival is monotonic time in seconds.
    void frame(int64_t number, double arrival);

    // Called once per screen refresh.
    Mix refresh(double time);

    double refreshPeriod() const { return m_refreshPeriod; }
    double framePeriod() const { return m_framePeriod; }
    bool nearMultiple() const;

private:
    Mix single(int64_t number) const;
    struct Stamp {
        int64_t number = 0;
        double nominal = 0.0;
    };

    static constexpr std::size_t kFrameHistory = 4;
    static constexpr std::size_t kIntervalHistory = 240;
    static constexpr double kGain = 0.002;           // gain of the frame grid
    static constexpr double kMargin = 0.002;         // 2 ms safety margin
    static constexpr double kPhaseGain = 0.1;        // gain of the refresh PLL
    static constexpr double kMaxJumpPeriods = 3.0;   // threshold for resetting the phase
    static constexpr double kPosGain = 0.01;         // gain of the position correction
    static constexpr double kMinShare = 1.0 / 32.0;  // shares below this are dropped
    static constexpr double kWeightSteps = 64.0;     // weights move in steps of 1/64

    double filterRefresh(double time);
    void updateRefreshPeriod(double time);

    double m_framePeriod = 1.0 / 60.0;
    double m_refreshPeriod = 1.0 / 60.0;
    Mode m_mode = Mode::Smooth;

    std::deque<Stamp> m_frames;
    std::deque<double> m_intervals;
    double m_intervalSum = 0.0;
    double m_prevRefresh = 0.0;
    bool m_haveRefresh = false;

    // PLL for the refresh time
    double m_pllTime = 0.0;
    double m_steps = 1.0;   // periods since the last refresh
    bool m_pllValid = false;

    bool m_haveFrame = false;
    double m_lastArrival = 0.0;
    int64_t m_newest = -1;
    double m_pos = 0.0;   // place on the screen, in frame numbers
    bool m_resetPending = false;
};

} // namespace konsolos
