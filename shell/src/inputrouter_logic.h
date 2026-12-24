#pragma once

#include <cstdint>

namespace konsolos {

enum class Key {
    Select,
    Start,
    Up,
    Down,
    Left,
    Right,
    A,
    B,
    X,
    Y,
    L,
    R,
    Return,
    Escape,
    Space,
    Digit0,
    Digit1,
    Digit2,
    Digit3,
    Digit4,
    Digit5,
    Digit6,
    Digit7,
    Digit8,
    MetaL,
    Other
};

enum class AppKind { Home, InProcess, External, Console };

enum class RouterAction {
    None,
    OpenPanel,
    ClosePanel,
    PanelLeft,
    PanelRight,
    PanelUp,
    PanelDown,
    PanelActivate,
    PanelClose,
    VolumeDown,
    VolumeUp,
    LastApp,
    Home,
    OpenMenu,
    OpenSettings,
    Back,
    PrevSection,
    NextSection,
    Activate,
    SwitchToApp,
    Lock,
    Escape
};

struct Modifiers {
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
    bool meta = false;
};

struct RouterContext {
    AppKind appKind = AppKind::Home;
    bool textFocus = false;
    bool panelOpen = false;
    bool locked = false;
};

struct RouterOut {
    bool consume = false;
    RouterAction action = RouterAction::None;
    int appNumber = -1;
};

class InputRouterLogic {
public:
    explicit InputRouterLogic(int doubleTapMs = 250, int holdMs = 600);

    RouterOut press(Key key, const Modifiers &mods, const RouterContext &ctx, int64_t nowMs);
    RouterOut release(Key key, const Modifiers &mods, const RouterContext &ctx, int64_t nowMs);
    RouterOut tick(int64_t nowMs, const RouterContext &ctx);

    bool pending() const;
    bool lockDown() const;
    // The automatic repeat of a held key whose press was swallowed is swallowed too.
    bool swallowsRepeat(Key key) const;

private:
    static int digitNumber(Key key);
    RouterOut pressInPanel(Key key, int64_t nowMs);
    void clearSelect();

    int m_doubleTapMs;
    int m_holdMs;

    bool m_selectDown = false;
    bool m_selectHoldDone = false;
    bool m_selectHoldCanceled = false;
    bool m_selectConsume = false;
    bool m_selectOpened = false;
    bool m_selectNavigated = false;
    // The panel opens when SELECT is released, never while it is held: a key pressed
    // together with it works without showing the panel at all.
    bool m_selectPendingOpen = false;
    int64_t m_selectAt = 0;
    int64_t m_lastSelectTap = -1000000;

    bool m_startDown = false;
    bool m_startConsume = false;
    bool m_startOpens = false;      // the menu, when START is released

    bool m_lockDown = false;
};

} // namespace konsolos
