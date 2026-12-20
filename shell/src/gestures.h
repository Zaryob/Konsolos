// pt35-shell: sistem tuşu hareketleri (SELECT / START / kilit); Qt GUI'den bağımsız.
#pragma once

#include <cstdint>

namespace pt35 {

enum class Btn { Select, Start, Left, Right, Lock, Other };

struct GestureOut {
    bool consume = false;
    bool home = false;
    bool quickSettings = false;
    bool lock = false;
    bool selectShort = false;
    bool startShort = false;
    int switcherStep = 0;
    bool switcherCommit = false;
    bool switcherCancel = false;
};

class ButtonGestures {
public:
    explicit ButtonGestures(int longPressMs = 600);

    void setHomeVisible(bool visible);
    bool homeVisible() const { return m_homeVisible; }

    GestureOut press(Btn b, int64_t nowMs);
    GestureOut release(Btn b, int64_t nowMs);
    GestureOut tick(int64_t nowMs);

    bool pending() const;
    bool switcherActive() const { return m_switcher; }

private:
    struct Press {
        bool down = false;
        int64_t at = 0;
        bool fired = false;     // uzun basış işlendi ya da iptal edildi
        bool swallow = false;   // basış ve bırakış kabuğa ait
    };

    bool longDue(const Press &p, int64_t nowMs) const;
    void cancelCombo();

    int m_longPressMs;
    bool m_homeVisible = true;
    Press m_select;
    Press m_start;
    bool m_lockDown = false;
    bool m_switcher = false;
    bool m_leftHeld = false;
    bool m_rightHeld = false;
};

} // namespace pt35
