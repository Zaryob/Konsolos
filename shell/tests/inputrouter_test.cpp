// InputRouterLogic testleri: SELECT / START / panel / klavye yedekleri (Qt GUI yok).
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
    // 1) Kısa SELECT: panel bırakınca açılır, açık kalır.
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

    // 2) İki kez SELECT (250 ms içinde): son uygulama.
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

    // 3) Panel açıkken yavaş SELECT: kapat.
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

    // 4) Basılı SELECT: 600 ms sonra ana ekran, bırakış yutulur.
    {
        InputRouterLogic logic;
        RouterContext ctx;
        RouterContext open;
        open.panelOpen = true;
        CHECK(logic.press(Key::Select, plain(), ctx, 0).action == RouterAction::None);
        CHECK(logic.tick(100, ctx).action == RouterAction::None);
        CHECK(logic.tick(250, ctx).action == RouterAction::OpenPanel);   // basılı kalınca panel
        CHECK(logic.tick(599, open).action == RouterAction::None);
        RouterOut o = logic.tick(600, open);
        CHECK(o.action == RouterAction::Home);
        CHECK(logic.tick(660, open).action != RouterAction::Home);
        CHECK(!logic.pending());
        o = logic.release(Key::Select, plain(), open, 700);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
    }

    // 5) Basılı SELECT + sağ, bırak: seçilene geç.
    {
        InputRouterLogic logic;
        RouterContext ctx;
        RouterContext open;
        open.panelOpen = true;
        CHECK(logic.press(Key::Select, plain(), ctx, 0).action == RouterAction::None);
        CHECK(logic.tick(260, ctx).action == RouterAction::OpenPanel);
        RouterOut o = logic.press(Key::Right, plain(), open, 320);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::PanelRight);
        CHECK(!logic.pending());
        CHECK(logic.tick(2000, open).action == RouterAction::None);
        o = logic.release(Key::Select, plain(), open, 2100);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::PanelActivate);
    }

    // 6) Konsol: kısa SELECT oyuna gider, basılı SELECT ana ekran.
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

    // 7) Konsol: SELECT+START ikisi de oyuna, uzun basış yok.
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

    // 8) Metin odağı: harfler geçer, SELECT/START çalışır.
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
        CHECK(o.action == RouterAction::OpenMenu);
        CHECK(logic.release(Key::Start, plain(), text, 120).consume);
        o = logic.press(Key::Select, plain(), text, 200);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        CHECK(logic.release(Key::Select, plain(), text, 260).action == RouterAction::OpenPanel);
    }

    // 9) Metin yok: A/B/L/R tasarım anlamları, X/Y uygulamaya.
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

    // 10) Dış uygulamada START iletilir; ana ekranda menü.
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
        CHECK(o.action == RouterAction::OpenMenu);
        CHECK(logic.release(Key::Start, plain(), home, 120).consume);
    }

    // 11) Panel gezinmesi.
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
        // Apps 7 and 8 (media, pins) have shortcuts too.
        o = logic.press(Key::Digit8, ctrlShift(), closed, 160);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::SwitchToApp);
        CHECK(o.appNumber == 8);
    }

    // 13) Meta sonra L: kilit, panel açılmaz.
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

    // 14) Kilitli: yalnızca kilit tuşu yutulur, diğerleri kilit ekranına gider.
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

    // 15) Dış ve konsol: A/B/L/R/X yutulmaz, eylem yok.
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

    // 15b) Panelde START ana ekran, sayılar uygulama.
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

    // 15c) Basılı SELECT ile birlikte: panel hiç açılmaz. B Esc, START ana ekran,
    // sayı uygulama; harf yazıya sızmaz.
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

        // Basılıyken yön: panel hemen açılır.
        CHECK(logic.press(Key::Select, plain(), app, 6000).action == RouterAction::None);
        CHECK(logic.press(Key::Right, plain(), app, 6100).action == RouterAction::OpenPanel);
    }

    // 16) Panel açıkken eşlenmeyen tuşlar (X, değiştirici) yutulur.
    {
        InputRouterLogic logic;
        RouterContext open;
        open.panelOpen = true;
        RouterOut o = logic.press(Key::X, plain(), open, 0);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        o = logic.press(Key::Other, plain(), open, 10);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::None);
        o = logic.press(Key::Digit3, plain(), open, 20);
        CHECK(o.consume);
        CHECK(o.action == RouterAction::SwitchToApp);
    }

    // 17) Basılı SELECT tekrarı: yutulan tuşun tekrarı uygulamaya sızmaz.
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

    // 18) START ve kilit tuşu tekrarları da yutulur.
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
