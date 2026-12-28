#include "inputrouter_logic.h"

namespace konsolos {

namespace {

RouterOut consumed(RouterAction action)
{
    RouterOut out;
    out.consume = true;
    out.action = action;
    return out;
}

// An external Wayland window and the console send the key to their own app.
bool forwardsKeys(AppKind kind)
{
    return kind == AppKind::External || kind == AppKind::Console;
}

} // namespace

InputRouterLogic::InputRouterLogic(int doubleTapMs, int holdMs)
    : m_doubleTapMs(doubleTapMs > 0 ? doubleTapMs : 250)
    , m_holdMs(holdMs > 0 ? holdMs : 600)
{
}

int InputRouterLogic::digitNumber(Key key)
{
    switch (key) {
    case Key::Digit0: return 0;
    case Key::Digit1: return 1;
    case Key::Digit2: return 2;
    case Key::Digit3: return 3;
    case Key::Digit4: return 4;
    case Key::Digit5: return 5;
    case Key::Digit6: return 6;
    case Key::Digit7: return 7;
    case Key::Digit8: return 8;
    default: return -1;
    }
}

bool InputRouterLogic::pending() const
{
    return m_selectDown && (m_selectPendingOpen || (!m_selectHoldDone && !m_selectHoldCanceled));
}

bool InputRouterLogic::lockDown() const
{
    return m_lockDown;
}

bool InputRouterLogic::swallowsRepeat(Key key) const
{
    switch (key) {
    case Key::Select: return m_selectDown && m_selectConsume;
    case Key::Start: return m_startDown && m_startConsume;
    case Key::MetaL: return m_lockDown;
    default: return false;
    }
}

void InputRouterLogic::clearSelect()
{
    m_selectDown = false;
    m_selectHoldDone = false;
    m_selectHoldCanceled = false;
    m_selectConsume = false;
    m_selectOpened = false;
    m_selectNavigated = false;
    m_selectPendingOpen = false;
}

RouterOut InputRouterLogic::pressInPanel(Key key, int64_t nowMs)
{
    switch (key) {
    case Key::Select: {
        if (m_selectDown)
            return consumed(RouterAction::None);
        m_selectDown = true;
        m_selectAt = nowMs;
        m_selectConsume = true;
        m_selectOpened = false;
        m_selectNavigated = false;
        m_selectHoldDone = false;
        m_selectHoldCanceled = true;   // in the panel a long press does not go home
        if (nowMs - m_lastSelectTap <= m_doubleTapMs)
            return consumed(RouterAction::LastApp);
        return consumed(RouterAction::ClosePanel);
    }
    case Key::Left:
    case Key::Right:
    case Key::Up:
    case Key::Down: {
        if (m_selectDown && !m_selectHoldDone) {
            m_selectHoldCanceled = true;   // navigating cancels the long press
            m_selectNavigated = true;
        }
        if (key == Key::Left)
            return consumed(RouterAction::PanelLeft);
        if (key == Key::Right)
            return consumed(RouterAction::PanelRight);
        if (key == Key::Up)
            return consumed(RouterAction::PanelUp);
        return consumed(RouterAction::PanelDown);
    }
    case Key::L:
    case Key::R:
        // The volume from anywhere, also from the terminal and from other programs.
        if (m_selectDown)
            m_selectHoldCanceled = true;
        return consumed(key == Key::L ? RouterAction::VolumeDown : RouterAction::VolumeUp);
    case Key::X:
        if (m_selectDown)
            m_selectHoldCanceled = true;
        return consumed(RouterAction::PanelClose);
    case Key::A:
    case Key::Return:
        return consumed(RouterAction::PanelActivate);
    case Key::B:
        // B while SELECT is held: Esc. On the device Esc can only be typed with Fn.
        if (m_selectDown) {
            m_selectHoldCanceled = true;
            return consumed(RouterAction::Escape);
        }
        return consumed(RouterAction::ClosePanel);
    case Key::Escape:
        return consumed(RouterAction::ClosePanel);
    case Key::Start:
        // SELECT, then START: the home screen from anywhere.
        if (m_startDown)
            return consumed(RouterAction::None);
        m_startDown = true;
        m_startConsume = true;
        m_startOpens = false;
        m_selectHoldCanceled = true;
        return consumed(RouterAction::Home);
    default:
        // The numbers in the corners of the panel's tiles.
        if (digitNumber(key) >= 0) {
            RouterOut out = consumed(RouterAction::SwitchToApp);
            out.appNumber = digitNumber(key);
            m_selectHoldCanceled = true;
            return out;
        }
        // With the panel open, the remaining keys do not leak to the app below.
        return consumed(RouterAction::None);
    }
}

RouterOut InputRouterLogic::press(Key key, const Modifiers &mods, const RouterContext &ctx, int64_t nowMs)
{
    if (ctx.locked) {
        // While locked, the lock key must not type an "l" into the password field.
        if (key == Key::MetaL) {
            m_lockDown = true;
            return consumed(RouterAction::None);
        }
        return RouterOut{};
    }

    // Keyboard equivalents: Ctrl+Shift+Space the panel, Ctrl+Shift+0…6 the home screen and
    // its tiles. Other digits belong to the app.
    if (mods.ctrl && mods.shift) {
        if (key == Key::Space)
            return consumed(ctx.panelOpen ? RouterAction::ClosePanel : RouterAction::OpenPanel);
        const int digit = digitNumber(key);
        if (digit >= 0 && digit <= 6) {
            RouterOut out;
            out.consume = true;
            out.action = RouterAction::SwitchToApp;
            out.appNumber = digit;
            return out;
        }
    }

    if (key == Key::MetaL) {
        if (m_lockDown)
            return consumed(RouterAction::None);
        m_lockDown = true;
        return consumed(RouterAction::Lock);
    }

    if (ctx.panelOpen)
        return pressInPanel(key, nowMs);

    // In the console SELECT goes to the game, and with an arrow it rewinds: then it is not a
    // long press.
    if (m_selectDown && !m_selectConsume && key != Key::Select)
        m_selectHoldCanceled = true;

    // SELECT is held and the panel is not open yet: keys pressed together with it. Lasts
    // until SELECT is released; in the console SELECT goes to the game and this is skipped.
    if (m_selectDown && m_selectConsume && !m_selectOpened) {
        switch (key) {
        case Key::B:
            m_selectPendingOpen = false;
            m_selectHoldCanceled = true;
            return consumed(RouterAction::Escape);
        case Key::Start:
            m_selectPendingOpen = false;
            m_selectHoldCanceled = true;
            m_startDown = true;
            m_startConsume = true;
            m_startOpens = false;
            return consumed(RouterAction::Home);
        case Key::L:
        case Key::R:
            m_selectPendingOpen = false;
            m_selectHoldCanceled = true;
            return consumed(key == Key::L ? RouterAction::VolumeDown : RouterAction::VolumeUp);
        case Key::Left:
        case Key::Right:
        case Key::Up:
        case Key::Down:
            // Navigating while SELECT is held: the panel opens at once.
            m_selectPendingOpen = false;
            m_selectOpened = true;
            return consumed(RouterAction::OpenPanel);
        default: {
            const int digit = digitNumber(key);
            if (digit >= 0) {
                m_selectPendingOpen = false;
                m_selectHoldCanceled = true;
                RouterOut out = consumed(RouterAction::SwitchToApp);
                out.appNumber = digit;
                return out;
            }
            return consumed(RouterAction::None);
        }
        }
    }

    // The same for START, whose menu opens when it is released.
    if (m_startDown && m_startConsume && key != Key::Start) {
        m_startOpens = false;
        if (key == Key::Y)
            return consumed(RouterAction::OpenSettings);
        if (key != Key::Select)
            return consumed(RouterAction::None);
    }

    switch (key) {
    case Key::Select: {
        if (m_selectDown)
            return m_selectConsume ? consumed(RouterAction::None) : RouterOut{};
        m_selectDown = true;
        m_selectAt = nowMs;
        m_selectOpened = false;
        m_selectNavigated = false;
        m_selectHoldDone = false;
        m_selectHoldCanceled = false;
        if (ctx.appKind == AppKind::Console) {
            m_selectConsume = false;
            if (m_startDown)
                m_selectHoldCanceled = true;   // SELECT+START oyuna gider
            return RouterOut{};
        }
        m_selectConsume = true;
        if (m_startDown) {
            m_selectHoldCanceled = true;
            return consumed(RouterAction::Home);
        }
        m_selectPendingOpen = true;
        return consumed(RouterAction::None);
    }
    case Key::Start: {
        if (m_startDown)
            return m_startConsume ? consumed(RouterAction::None) : RouterOut{};
        m_startDown = true;
        m_startConsume = !forwardsKeys(ctx.appKind);
        if (!m_startConsume) {
            if (m_selectDown)
                m_selectHoldCanceled = true;
            return RouterOut{};
        }
        m_startOpens = true;
        return consumed(RouterAction::None);
    }
    default:
        break;
    }

    // Text focus and external apps: all letters (A/B/X/Y/L/R) go to the app.
    if (ctx.textFocus || forwardsKeys(ctx.appKind))
        return RouterOut{};

    if (mods.ctrl || mods.alt || mods.meta)
        return RouterOut{};

    switch (key) {
    case Key::A: return consumed(RouterAction::Activate);
    case Key::B: return consumed(RouterAction::Back);
    case Key::L: return consumed(RouterAction::PrevSection);
    case Key::R: return consumed(RouterAction::NextSection);
    default: return RouterOut{};
    }
}

RouterOut InputRouterLogic::release(Key key, const Modifiers &mods, const RouterContext &ctx, int64_t nowMs)
{
    (void)mods;
    if (key == Key::MetaL) {
        if (ctx.locked) {
            m_lockDown = false;
            return consumed(RouterAction::None);
        }
        if (!m_lockDown)
            return RouterOut{};
        m_lockDown = false;
        return consumed(RouterAction::None);
    }

    if (ctx.locked) {
        // Locked while one of them was held: it must not count as held for ever.
        if (key == Key::Select)
            clearSelect();
        if (key == Key::Start)
            m_startDown = m_startConsume = m_startOpens = false;
        return RouterOut{};
    }

    if (key == Key::Select) {
        if (!m_selectDown)
            return RouterOut{};
        const bool consume = m_selectConsume;
        const bool done = m_selectHoldDone;
        const bool opened = m_selectOpened;
        const bool navigated = m_selectNavigated;
        const bool pendingOpen = m_selectPendingOpen;
        const bool held = !m_selectHoldCanceled && nowMs - m_selectAt >= m_holdMs;
        clearSelect();

        RouterOut out;
        out.consume = consume;
        if (consume && !done) {
            m_lastSelectTap = nowMs;
            if (held && !navigated)
                out.action = RouterAction::Home;
            else if (pendingOpen)
                out.action = RouterAction::OpenPanel;   // short press: open now
            else if (opened && navigated)
                out.action = RouterAction::PanelActivate;
        }
        return out;
    }

    if (key == Key::Start) {
        if (!m_startDown)
            return RouterOut{};
        m_startDown = false;
        const bool consume = m_startConsume;
        m_startConsume = false;
        RouterOut out;
        out.consume = consume;
        if (m_startOpens)
            out.action = RouterAction::OpenMenu;
        m_startOpens = false;
        return out;
    }

    return RouterOut{};
}

RouterOut InputRouterLogic::tick(int64_t nowMs, const RouterContext &ctx)
{
    if (ctx.locked)
        return RouterOut{};
    // A long press goes home when SELECT is released: until then B can still make it Esc. In
    // the console the game has the key, so there it happens at once.
    if (m_selectDown && !m_selectConsume && !m_selectHoldDone && !m_selectHoldCanceled
        && nowMs - m_selectAt >= m_holdMs) {
        m_selectHoldDone = true;
        return consumed(RouterAction::Home);
    }
    return RouterOut{};
}

} // namespace konsolos
