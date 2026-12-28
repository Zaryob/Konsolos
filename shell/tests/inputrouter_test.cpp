// InputRouterLogic tests: SELECT / START / panel / keyboard fallbacks (no Qt GUI).
#include "inputrouter_logic.h"

#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

using konsolos::AppKind;
using konsolos::InputRouterLogic;
using konsolos::Key;
using konsolos::Modifiers;
using konsolos::RouterAction;
using konsolos::RouterContext;
using konsolos::RouterOut;

namespace {

Modifiers plain()
{
    return Modifiers{};
}

Modifiers ctrlShift()
{
    Modifiers m;
    m.ctrl = true;
    m.shift = true;
    return m;
}

Modifiers meta()
{
    Modifiers m;
    m.meta = true;
    return m;
}

} // namespace

int main()
{
    // 1) Short SELECT: the panel opens on release and stays open.
    {
        InputRouterLogic logic;
        RouterContext ctx;
        RouterOut o = logic.press(Key::Select, plain(), ctx, 0);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        CHECK(logic.pending());
        RouterContext open = ctx;
        open.panelOpen = true;
        o = logic.release(Key::Select, plain(), ctx, 80);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::OpenPanel);
        CHECK(!logic.pending());
        CHECK(logic.tick(700, open).action == RouterAction::None);
    }

    // 2) SELECT twice (within 250 ms): last app.
    {
        InputRouterLogic logic;
        RouterContext ctx;
        RouterContext open = ctx;
        open.panelOpen = true;
        RouterOut o = logic.press(Key::Select, plain(), ctx, 0);
        CHECK(o.action == RouterAction::None);
        CHECK(logic.release(Key::Select, plain(), ctx, 60).action == RouterAction::OpenPanel);
        o = logic.press(Key::Select, plain(), open, 200);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::LastApp);
        o = logic.release(Key::Select, plain(), open, 240);
        CHECK(o.consume);
    }

    // 3) Slow SELECT with the panel open: close it.
    {
        InputRouterLogic logic;
        RouterContext open;
        open.panelOpen = true;
        RouterOut o = logic.press(Key::Select, plain(), open, 1000);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::ClosePanel);
        CHECK(!logic.pending());
        o = logic.release(Key::Select, plain(), open, 1040);
        CHECK(o.consume);
    }

    // 4) Held SELECT: after 600 ms the release goes to the home screen.
    {
        InputRouterLogic logic;
        RouterContext ctx;
        RouterContext open;
        open.panelOpen = true;
        CHECK(logic.press(Key::Select, plain(), ctx, 0).action == RouterAction::None);
        CHECK(logic.tick(100, ctx).action == RouterAction::None);
        for (int now = 50; now < 700; now += 50)
            CHECK(logic.tick(now, ctx).action == RouterAction::None);    // nothing while held
        RouterOut o = logic.release(Key::Select, plain(), ctx, 700);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::Home);
        CHECK(!logic.pending());
    }

    // 4a) In the console SELECT alone goes home after 600 ms; with an arrow it rewinds the game,
    // however long, and both keys reach the console.
    {
        RouterContext ctx;
        ctx.appKind = AppKind::Console;
        InputRouterLogic alone;
        CHECK(!alone.press(Key::Select, plain(), ctx, 0).consume);
        CHECK(alone.tick(650, ctx).action == RouterAction::Home);

        InputRouterLogic logic;
        CHECK(!logic.press(Key::Select, plain(), ctx, 0).consume);
        CHECK(!logic.press(Key::Left, plain(), ctx, 150).consume);
        for (int now = 200; now < 5000; now += 100)
            CHECK(logic.tick(now, ctx).action == RouterAction::None);
        CHECK(!logic.release(Key::Left, plain(), ctx, 5000).consume);
        CHECK(logic.tick(6000, ctx).action == RouterAction::None);
        RouterOut o = logic.release(Key::Select, plain(), ctx, 6100);
        CHECK(!o.consume && o.action == RouterAction::None);
    }

    // 4b) B while SELECT is held is Esc however long it has been held, and no home screen after.
    {
        InputRouterLogic logic;
        RouterContext ctx;
        RouterContext open;
        open.panelOpen = true;
        logic.press(Key::Select, plain(), ctx, 0);
        CHECK(logic.tick(900, ctx).action == RouterAction::None);
        RouterOut o = logic.press(Key::B, plain(), ctx, 1500);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::Escape);
        logic.release(Key::B, plain(), ctx, 1550);
        o = logic.release(Key::Select, plain(), ctx, 1700);
        CHECK(o.consume);
        CHECK(o.action != RouterAction::Home);
    }

    // 4c) L and R with SELECT held: the volume, without the panel; in the panel too.
    {
        InputRouterLogic logic;
        RouterContext ctx;
        RouterContext open;
        open.panelOpen = true;
        logic.press(Key::Select, plain(), ctx, 0);
        CHECK(logic.press(Key::R, plain(), ctx, 700).action == RouterAction::VolumeUp);
        CHECK(logic.press(Key::L, plain(), ctx, 800).action == RouterAction::VolumeDown);
        CHECK(logic.release(Key::Select, plain(), ctx, 900).action == RouterAction::None);

        logic.press(Key::Select, plain(), ctx, 2000);
        CHECK(logic.press(Key::Right, plain(), ctx, 2100).action == RouterAction::OpenPanel);
        CHECK(logic.press(Key::L, plain(), open, 2400).action == RouterAction::VolumeDown);
        CHECK(logic.press(Key::R, plain(), open, 2900).action == RouterAction::VolumeUp);
        CHECK(logic.press(Key::X, plain(), open, 3000).action == RouterAction::PanelClose);
        RouterOut o = logic.release(Key::Select, plain(), open, 3200);
        CHECK(o.consume);
        CHECK(o.action != RouterAction::Home);
    }

    // 5) Held SELECT + right, release: switch to the selected app.
    {
        InputRouterLogic logic;
        RouterContext ctx;
        RouterContext open;
        open.panelOpen = true;
        CHECK(logic.press(Key::Select, plain(), ctx, 0).action == RouterAction::None);
        CHECK(logic.press(Key::Right, plain(), ctx, 260).action == RouterAction::OpenPanel);
        RouterOut o = logic.press(Key::Right, plain(), open, 320);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::PanelRight);
        CHECK(!logic.pending());
        CHECK(logic.tick(2000, open).action == RouterAction::None);
        o = logic.release(Key::Select, plain(), open, 2100);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::PanelActivate);
    }

    // 6) Console: short SELECT goes to the game, held SELECT to the home screen.
    {
        InputRouterLogic logic;
        RouterContext console;
        console.appKind = AppKind::Console;
        RouterOut o = logic.press(Key::Select, plain(), console, 0);
        CHECK(!o.consume);
        CHECK(o.action == RouterAction::None);
        o = logic.release(Key::Select, plain(), console, 100);
        CHECK(!o.consume);
        CHECK(!logic.pending());
        CHECK(logic.tick(700, console).action == RouterAction::None);

        CHECK(!logic.press(Key::Select, plain(), console, 1000).consume);
        CHECK(logic.pending());
        CHECK(logic.tick(1600, console).action == RouterAction::Home);
        CHECK(logic.tick(1700, console).action != RouterAction::Home);
        CHECK(!logic.release(Key::Select, plain(), console, 1800).consume);
    }

    // 7) Console: SELECT+START both go to the game, no long press.
    {
        InputRouterLogic logic;
        RouterContext console;
        console.appKind = AppKind::Console;
        CHECK(!logic.press(Key::Select, plain(), console, 0).consume);
        RouterOut o = logic.press(Key::Start, plain(), console, 100);
        CHECK(!o.consume);
        CHECK(!logic.pending());
        CHECK(logic.tick(1000, console).action == RouterAction::None);
        o = logic.release(Key::Select, plain(), console, 1100);
        CHECK(!o.consume);
        o = logic.release(Key::Start, plain(), console, 1200);
        CHECK(!o.consume);
    }

    // 8) Text focus: letters pass through, SELECT/START work.
    {
        InputRouterLogic logic;
        RouterContext text;
        text.appKind = AppKind::InProcess;
        text.textFocus = true;
        const Key letters[] = { Key::A, Key::B, Key::X, Key::Y, Key::L, Key::R };
        for (Key k : letters) {
            CHECK(!logic.press(k, plain(), text, 0).consume);
            CHECK(!logic.release(k, plain(), text, 20).consume);
        }
        RouterOut o = logic.press(Key::Start, plain(), text, 100);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        CHECK(logic.release(Key::Start, plain(), text, 120).action == RouterAction::OpenMenu);
        o = logic.press(Key::Select, plain(), text, 200);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        CHECK(logic.release(Key::Select, plain(), text, 260).action == RouterAction::OpenPanel);
    }

    // 9) No text: A/B/L/R as designed, X/Y to the app.
    {
        InputRouterLogic logic;
        RouterContext app;
        app.appKind = AppKind::InProcess;
        RouterOut o = logic.press(Key::A, plain(), app, 0);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::Activate);
        o = logic.press(Key::B, plain(), app, 10);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::Back);
        o = logic.press(Key::L, plain(), app, 20);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::PrevSection);
        o = logic.press(Key::R, plain(), app, 30);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::NextSection);
        CHECK(!logic.press(Key::X, plain(), app, 40).consume);
        CHECK(!logic.press(Key::Y, plain(), app, 50).consume);
        CHECK(!logic.press(Key::Return, plain(), app, 60).consume);
    }

    // 10) START is passed on in an external app; on the home screen it opens the menu.
    {
        InputRouterLogic logic;
        RouterContext ext;
        ext.appKind = AppKind::External;
        RouterOut o = logic.press(Key::Start, plain(), ext, 0);
        CHECK(!o.consume);
        CHECK(!logic.release(Key::Start, plain(), ext, 30).consume);

        RouterContext home;
        o = logic.press(Key::Start, plain(), home, 100);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        o = logic.release(Key::Start, plain(), home, 120);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::OpenMenu);
    }

    // 10b) Together with a held START, however long: the menu never opens. Y is the settings,
    // SELECT the home screen, and nothing leaks into text.
    {
        InputRouterLogic logic;
        RouterContext app;
        app.appKind = AppKind::InProcess;
        app.textFocus = true;
        CHECK(logic.press(Key::Start, plain(), app, 0).action == RouterAction::None);
        CHECK(logic.tick(2000, app).action == RouterAction::None);
        RouterOut o = logic.press(Key::Y, plain(), app, 2500);
        CHECK(o.consume && o.action == RouterAction::OpenSettings);
        o = logic.release(Key::Start, plain(), app, 2600);
        CHECK(o.consume && o.action == RouterAction::None);

        logic.press(Key::Start, plain(), app, 3000);
        o = logic.press(Key::A, plain(), app, 3100);
        CHECK(o.consume && o.action == RouterAction::None);
        CHECK(logic.release(Key::Start, plain(), app, 3200).action == RouterAction::None);

        logic.press(Key::Start, plain(), app, 4000);
        CHECK(logic.press(Key::Select, plain(), app, 4100).action == RouterAction::Home);
        CHECK(logic.release(Key::Select, plain(), app, 5000).action == RouterAction::None);
        CHECK(logic.release(Key::Start, plain(), app, 5100).action == RouterAction::None);

        // Held for a while and alone, it is still the menu.
        logic.press(Key::Start, plain(), app, 6000);
        CHECK(logic.release(Key::Start, plain(), app, 7500).action == RouterAction::OpenMenu);

        // The lock came in between: afterwards the keys work as usual.
        RouterContext locked = app;
        locked.locked = true;
        logic.press(Key::Start, plain(), app, 8000);
        logic.release(Key::Start, plain(), locked, 8500);
        CHECK(!logic.press(Key::A, plain(), app, 9000).consume);
        logic.press(Key::Select, plain(), app, 9500);
        logic.release(Key::Select, plain(), locked, 9900);
        CHECK(!logic.press(Key::A, plain(), app, 10000).consume);
    }

    // 11) Navigating in the panel.
    {
        InputRouterLogic logic;
        RouterContext open;
        open.panelOpen = true;
        RouterOut o = logic.press(Key::Left, plain(), open, 0);
        CHECK(o.consume && o.action == RouterAction::PanelLeft);
        o = logic.press(Key::Right, plain(), open, 10);
        CHECK(o.consume && o.action == RouterAction::PanelRight);
        o = logic.press(Key::Up, plain(), open, 20);
        CHECK(o.consume && o.action == RouterAction::PanelUp);
        o = logic.press(Key::Down, plain(), open, 30);
        CHECK(o.consume && o.action == RouterAction::PanelDown);
        o = logic.press(Key::A, plain(), open, 40);
        CHECK(o.consume && o.action == RouterAction::PanelActivate);
        o = logic.press(Key::Return, plain(), open, 50);
        CHECK(o.consume && o.action == RouterAction::PanelActivate);
        o = logic.press(Key::B, plain(), open, 60);
        CHECK(o.consume && o.action == RouterAction::ClosePanel);
        o = logic.press(Key::Escape, plain(), open, 70);
        CHECK(o.consume && o.action == RouterAction::ClosePanel);
    }

    // 12) Ctrl+Shift+Space panel, Ctrl+Shift+0…6 uygulama.
    {
        InputRouterLogic logic;
        RouterContext closed;
        RouterContext open;
        open.panelOpen = true;
        RouterOut o = logic.press(Key::Space, ctrlShift(), closed, 0);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::OpenPanel);
        o = logic.press(Key::Space, ctrlShift(), open, 40);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::ClosePanel);
        o = logic.press(Key::Digit3, ctrlShift(), closed, 80);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::SwitchToApp);
        CHECK(o.appNumber == 3);
        o = logic.press(Key::Digit0, ctrlShift(), closed, 120);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::SwitchToApp);
        CHECK(o.appNumber == 0);
        // The home screen has six tiles; 7 and 8 belong to the app.
        o = logic.press(Key::Digit8, ctrlShift(), closed, 160);
        CHECK(!o.consume);
        CHECK(o.action == RouterAction::None);
    }

    // 13) Meta, then L: lock; the panel does not open.
    {
        InputRouterLogic logic;
        RouterContext ctx;
        RouterOut o = logic.press(Key::Other, meta(), ctx, 0);
        CHECK(!o.consume);
        CHECK(o.action == RouterAction::None);
        CHECK(!logic.pending());
        o = logic.press(Key::MetaL, plain(), ctx, 10);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::Lock);
        o = logic.release(Key::MetaL, plain(), ctx, 60);
        CHECK(o.consume);
    }

    // 14) Locked: only the lock key is swallowed, the others go to the lock screen.
    {
        InputRouterLogic logic;
        RouterContext locked;
        locked.locked = true;
        CHECK(!logic.press(Key::Select, plain(), locked, 0).consume);
        CHECK(!logic.release(Key::Select, plain(), locked, 50).consume);
        RouterOut o = logic.press(Key::MetaL, plain(), locked, 100);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        o = logic.release(Key::MetaL, plain(), locked, 120);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        CHECK(!logic.press(Key::A, plain(), locked, 150).consume);
        CHECK(!logic.release(Key::A, plain(), locked, 160).consume);
        CHECK(logic.tick(2000, locked).action == RouterAction::None);
        CHECK(!logic.pending());
    }

    // 15) External app and console: A/B/L/R/X are not swallowed, no action.
    {
        const AppKind kinds[] = { AppKind::External, AppKind::Console };
        const Key keys[] = { Key::A, Key::B, Key::L, Key::R, Key::X };
        for (AppKind kind : kinds) {
            InputRouterLogic logic;
            RouterContext ctx;
            ctx.appKind = kind;
            for (Key k : keys) {
                RouterOut o = logic.press(k, plain(), ctx, 0);
                CHECK(!o.consume);
                CHECK(o.action == RouterAction::None);
                o = logic.release(k, plain(), ctx, 20);
                CHECK(!o.consume);
                CHECK(o.action == RouterAction::None);
            }
        }
    }

    // 15b) In the panel START goes home and digits open apps.
    {
        InputRouterLogic logic;
        RouterContext app;
        app.appKind = AppKind::InProcess;
        app.textFocus = true;
        RouterContext open = app;
        open.panelOpen = true;
        CHECK(logic.press(Key::Select, plain(), app, 0).action == RouterAction::None);
        CHECK(logic.release(Key::Select, plain(), app, 40).action == RouterAction::OpenPanel);
        CHECK(logic.press(Key::Start, plain(), open, 900).action == RouterAction::Home);
        CHECK(logic.release(Key::Start, plain(), app, 950).consume);
        RouterOut o = logic.press(Key::Digit3, plain(), open, 2000);
        CHECK(o.consume && o.action == RouterAction::SwitchToApp && o.appNumber == 3);
    }

    // 15c) Together with a held SELECT: the panel never opens. B is Esc, START goes home,
    // a digit opens an app; letters do not leak into text.
    {
        InputRouterLogic logic;
        RouterContext app;
        app.appKind = AppKind::InProcess;
        app.textFocus = true;
        CHECK(logic.press(Key::Select, plain(), app, 0).action == RouterAction::None);
        RouterOut o = logic.press(Key::B, plain(), app, 120);
        CHECK(o.consume && o.action == RouterAction::Escape);
        CHECK(logic.tick(300, app).action == RouterAction::None);
        CHECK(logic.tick(900, app).action == RouterAction::None);
        o = logic.release(Key::Select, plain(), app, 1000);
        CHECK(o.consume && o.action == RouterAction::None);

        CHECK(logic.press(Key::Select, plain(), app, 2000).action == RouterAction::None);
        o = logic.press(Key::Start, plain(), app, 2100);
        CHECK(o.consume && o.action == RouterAction::Home);
        CHECK(logic.release(Key::Start, plain(), app, 2200).consume);
        o = logic.release(Key::Select, plain(), app, 2300);
        CHECK(o.consume && o.action == RouterAction::None);

        CHECK(logic.press(Key::Select, plain(), app, 4000).action == RouterAction::None);
        o = logic.press(Key::Digit2, plain(), app, 4100);
        CHECK(o.consume && o.action == RouterAction::SwitchToApp && o.appNumber == 2);
        CHECK(logic.press(Key::X, plain(), app, 4150).consume);
        o = logic.release(Key::Select, plain(), app, 4200);
        CHECK(o.action == RouterAction::None);

        // Direction while held: the panel opens at once.
        CHECK(logic.press(Key::Select, plain(), app, 6000).action == RouterAction::None);
        CHECK(logic.press(Key::Right, plain(), app, 6100).action == RouterAction::OpenPanel);
    }

    // 16) With the panel open, unmapped keys (Y, modifiers) are swallowed.
    {
        InputRouterLogic logic;
        RouterContext open;
        open.panelOpen = true;
        RouterOut o = logic.press(Key::Y, plain(), open, 0);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        o = logic.press(Key::Other, plain(), open, 10);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        o = logic.press(Key::Digit3, plain(), open, 20);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::SwitchToApp);
    }

    // 17) Repeats of a held SELECT: the repeat of a swallowed key does not leak to the app.
    {
        InputRouterLogic logic;
        RouterContext app;
        app.appKind = AppKind::InProcess;
        CHECK(logic.press(Key::Select, plain(), app, 0).consume);
        CHECK(logic.swallowsRepeat(Key::Select));
        CHECK(!logic.swallowsRepeat(Key::A));
        CHECK(!logic.swallowsRepeat(Key::X));
        RouterContext open = app;
        open.panelOpen = true;
        CHECK(logic.release(Key::Select, plain(), open, 80).consume);
        CHECK(!logic.swallowsRepeat(Key::Select));

        InputRouterLogic console;
        RouterContext consoleCtx;
        consoleCtx.appKind = AppKind::Console;
        CHECK(!console.press(Key::Select, plain(), consoleCtx, 0).consume);
        CHECK(!console.swallowsRepeat(Key::Select));
        CHECK(!console.release(Key::Select, plain(), consoleCtx, 100).consume);
        CHECK(!console.swallowsRepeat(Key::Select));
    }

    // 18) Repeats of START and of the lock key are swallowed too.
    {
        InputRouterLogic logic;
        RouterContext home;
        CHECK(logic.press(Key::Start, plain(), home, 0).consume);
        CHECK(logic.swallowsRepeat(Key::Start));
        CHECK(logic.release(Key::Start, plain(), home, 50).consume);
        CHECK(!logic.swallowsRepeat(Key::Start));

        RouterContext ctx;
        CHECK(logic.press(Key::MetaL, plain(), ctx, 100).action == RouterAction::Lock);
        CHECK(logic.swallowsRepeat(Key::MetaL));
        CHECK(logic.release(Key::MetaL, plain(), ctx, 150).consume);
        CHECK(!logic.swallowsRepeat(Key::MetaL));
    }

    std::printf("inputrouter_test: ok\n");
    return 0;
}
