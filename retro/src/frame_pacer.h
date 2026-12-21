// Kare hızlandırıcı: oyun karelerini ekran tazeleme hızına dağıtır.
// Qt'den bağımsız; yalnızca çizim iş parçacığından kullanılır.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>

namespace konsolos {

// Ekranda gösterilecek kare çifti. weight, newer karenin payıdır.
// older == newer ise tek kare çizilir. older < 0 ise gösterilecek kare yok.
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

    // Duraklama, hızlı ileri veya atlama sonrası: en yeni kare gösterilir.
    void reset();

    // Emülasyon tarafından gelen kare; arrival saniye cinsinden monoton saat.
    void frame(int64_t number, double arrival);

    // Her ekran tazelemesinde bir kez çağrılır.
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
    static constexpr double kGain = 0.002;           // kare ızgarası kazancı
    static constexpr double kMargin = 0.002;         // 2 ms güvenlik payı
    static constexpr double kPhaseGain = 0.1;        // tazeleme PLL kazancı
    static constexpr double kMaxJumpPeriods = 3.0;   // faz sıfırlama eşiği
    static constexpr double kPosGain = 0.01;         // konum düzeltme kazancı
    static constexpr double kMinShare = 1.0 / 32.0;  // altındaki pay atılır
    static constexpr double kWeightSteps = 64.0;     // ağırlık adımı 1/64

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

    // Tazeleme anı PLL'i
    double m_pllTime = 0.0;
    double m_steps = 1.0;   // son yenilemeden bu yana geçen dönem sayısı
    bool m_pllValid = false;

    bool m_haveFrame = false;
    double m_lastArrival = 0.0;
    int64_t m_newest = -1;
    double m_pos = 0.0;   // ekrandaki yer, kare numarası cinsinden
    bool m_resetPending = false;
};

} // namespace konsolos
