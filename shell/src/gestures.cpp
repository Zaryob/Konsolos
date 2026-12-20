#include "gestures.h"

namespace pt35 {

ButtonGestures::ButtonGestures(int longPressMs)
    : m_longPressMs(longPressMs > 0 ? longPressMs : 600)
{
}

void ButtonGestures::setHomeVisible(bool visible)
{
    m_homeVisible = visible;
}

bool ButtonGestures::longDue(const Press &p, int64_t nowMs) const
{
    return p.down && !p.fired && nowMs - p.at >= m_longPressMs;
}

void ButtonGestures::cancelCombo()
{
    // SELECT+START: iki uzun basışı da düşür, iki tuşu da uygulamaya ilet.
    m_select.fired = true;
    m_start.fired = true;
    m_select.swallow = false;
    m_start.swallow = false;
}

GestureOut ButtonGestures::press(Btn b, int64_t nowMs)
{
    GestureOut out;
    switch (b) {
    case Btn::Select:
        if (m_select.down)
            return out;
        m_select = Press{};
        m_select.down = true;
        m_select.at = nowMs;
        if (m_start.down) {
            cancelCombo();
            return out;
        }
        m_select.swallow = m_homeVisible;
        out.consume = m_homeVisible;
        return out;

    case Btn::Start:
        if (m_start.down)
            return out;
        m_start = Press{};
        m_start.down = true;
        m_start.at = nowMs;
        if (m_select.down) {
            cancelCombo();
            if (m_switcher) {
                m_switcher = false;
                out.switcherCancel = true;
            }
            return out;
        }
        m_start.swallow = m_homeVisible;
        out.consume = m_homeVisible;
        return out;

    case Btn::Left:
    case Btn::Right:
        if (!m_select.down)
            return out;
        if (b == Btn::Left)
            m_leftHeld = true;
        else
            m_rightHeld = true;
        m_select.fired = true;      // bekleyen uzun basış iptal
        m_switcher = true;
        out.consume = true;
        out.switcherStep = (b == Btn::Right) ? 1 : -1;
        return out;

    case Btn::Lock:
        if (m_lockDown)
            return out;
        m_lockDown = true;
        out.consume = true;
        out.lock = true;
        return out;

    case Btn::Other:
        if (m_switcher) {
            m_switcher = false;
            out.switcherCancel = true;
        }
        return out;
    }
    return out;
}

GestureOut ButtonGestures::release(Btn b, int64_t nowMs)
{
    (void)nowMs;
    GestureOut out;
    switch (b) {
    case Btn::Select: {
        if (!m_select.down)
            return out;
        m_select.down = false;
        const bool fired = m_select.fired;
        const bool swallow = m_select.swallow;
        m_select.fired = false;
        m_select.swallow = false;
        if (m_switcher) {
            m_switcher = false;
            out.consume = true;
            out.switcherCommit = true;
            return out;
        }
        out.consume = swallow;
        out.selectShort = swallow && !fired;
        return out;
    }

    case Btn::Start: {
        if (!m_start.down)
            return out;
        m_start.down = false;
        const bool fired = m_start.fired;
        const bool swallow = m_start.swallow;
        m_start.fired = false;
        m_start.swallow = false;
        out.consume = swallow;
        out.startShort = swallow && !fired;
        return out;
    }

    case Btn::Left:
        if (m_leftHeld) {
            m_leftHeld = false;
            out.consume = true;
        }
        return out;

    case Btn::Right:
        if (m_rightHeld) {
            m_rightHeld = false;
            out.consume = true;
        }
        return out;

    case Btn::Lock:
        if (m_lockDown) {
            m_lockDown = false;
            out.consume = true;
        }
        return out;

    case Btn::Other:
        return out;
    }
    return out;
}

GestureOut ButtonGestures::tick(int64_t nowMs)
{
    GestureOut out;
    if (longDue(m_select, nowMs)) {
        m_select.fired = true;
        if (!m_homeVisible)
            out.home = true;
    }
    if (longDue(m_start, nowMs)) {
        m_start.fired = true;
        out.quickSettings = true;
    }
    return out;
}

bool ButtonGestures::pending() const
{
    return (m_select.down && !m_select.fired) || (m_start.down && !m_start.fired);
}

} // namespace pt35
