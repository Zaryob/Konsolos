// ButtonGestures testleri: SELECT / START / kilit hareketleri (Qt GUI yok).
#include "gestures.h"

#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

using pt35::Btn;
using pt35::ButtonGestures;
using pt35::GestureOut;

int main()
{
    // 1) Uygulamada kısa SELECT: hemen iletilir, hareket yok.
    {
        ButtonGestures g;
        g.setHomeVisible(false);
        GestureOut o = g.press(Btn::Select, 0);
        CHECK(!o.consume);
        CHECK(!o.home);
        CHECK(g.pending());
        o = g.release(Btn::Select, 100);
        CHECK(!o.consume);
        CHECK(!o.selectShort);
        CHECK(!g.pending());
        o = g.tick(700);
        CHECK(!o.home);
    }

    // 2) Uygulamada uzun SELECT: tam bir kez ana ekran, basış/bırakış iletilir.
    {
        ButtonGestures g;
        g.setHomeVisible(false);
        CHECK(!g.press(Btn::Select, 0).consume);
        CHECK(!g.tick(599).home);
        GestureOut o = g.tick(600);
        CHECK(o.home);
        CHECK(!o.consume);
        CHECK(!o.quickSettings);
        CHECK(!g.tick(700).home);
        CHECK(!g.pending());
        o = g.release(Btn::Select, 800);
        CHECK(!o.consume);
        CHECK(!o.selectShort);
    }

    // 3) Uygulamada uzun START: hızlı ayarlar.
    {
        ButtonGestures g;
        g.setHomeVisible(false);
        CHECK(!g.press(Btn::Start, 0).consume);
        CHECK(!g.tick(599).quickSettings);
        GestureOut o = g.tick(600);
        CHECK(o.quickSettings);
        CHECK(!o.home);
        CHECK(!g.tick(900).quickSettings);
        o = g.release(Btn::Start, 1000);
        CHECK(!o.consume);
        CHECK(!o.startShort);
    }

    // 4) Ana ekran: kısa SELECT/START yutulur ve kısa basış bildirilir.
    {
        ButtonGestures g;
        g.setHomeVisible(true);
        GestureOut o = g.press(Btn::Select, 0);
        CHECK(o.consume);
        o = g.release(Btn::Select, 100);
        CHECK(o.consume);
        CHECK(o.selectShort);
        CHECK(!o.home);

        o = g.press(Btn::Start, 200);
        CHECK(o.consume);
        o = g.release(Btn::Start, 300);
        CHECK(o.consume);
        CHECK(o.startShort);

        // Uzun START ana ekranda hızlı ayarlar; kısa basış sayılmaz.
        CHECK(g.press(Btn::Start, 400).consume);
        o = g.tick(1000);
        CHECK(o.quickSettings);
        o = g.release(Btn::Start, 1100);
        CHECK(o.consume);
        CHECK(!o.startShort);

        // Uzun SELECT ana ekranda hiçbir şey yapmaz.
        CHECK(g.press(Btn::Select, 1200).consume);
        o = g.tick(1800);
        CHECK(!o.home);
        CHECK(!o.quickSettings);
        o = g.release(Btn::Select, 1900);
        CHECK(o.consume);
        CHECK(!o.selectShort);
    }

    // 5) SELECT + sağ + sağ, sonra bırak: iki adım ve commit; oklar yutulur.
    {
        ButtonGestures g;
        g.setHomeVisible(false);
        CHECK(!g.press(Btn::Select, 0).consume);
        CHECK(!g.switcherActive());

        GestureOut o = g.press(Btn::Right, 50);
        CHECK(o.consume);
        CHECK(o.switcherStep == 1);
        CHECK(g.switcherActive());
        CHECK(o.switcherCommit == false);

        o = g.release(Btn::Right, 80);
        CHECK(o.consume);

        o = g.press(Btn::Right, 100);
        CHECK(o.consume);
        CHECK(o.switcherStep == 1);
        o = g.release(Btn::Right, 120);
        CHECK(o.consume);

        CHECK(!g.tick(2000).home);      // uzun basış iptal edildi
        CHECK(!g.pending());

        o = g.release(Btn::Select, 2100);
        CHECK(o.consume);
        CHECK(o.switcherCommit);
        CHECK(!o.selectShort);
        CHECK(!g.switcherActive());
    }

    // 6) SELECT + sağ, sonra başka tuş: iptal, o tuş iletilir.
    {
        ButtonGestures g;
        g.setHomeVisible(false);
        g.press(Btn::Select, 0);
        GestureOut o = g.press(Btn::Right, 20);
        CHECK(o.consume);
        CHECK(o.switcherStep == 1);
        CHECK(g.switcherActive());

        o = g.press(Btn::Other, 40);
        CHECK(!o.consume);
        CHECK(o.switcherCancel);
        CHECK(!g.switcherActive());

        o = g.release(Btn::Select, 60);
        CHECK(!o.consume);
        CHECK(!o.switcherCommit);
        CHECK(!o.selectShort);

        // Aynı akış ana ekranda: bırakış yutulur, kısa basış sayılmaz.
        g.setHomeVisible(true);
        CHECK(g.press(Btn::Select, 1000).consume);
        o = g.press(Btn::Right, 1020);
        CHECK(o.consume && o.switcherStep == 1);
        o = g.press(Btn::Other, 1040);
        CHECK(!o.consume && o.switcherCancel);
        o = g.release(Btn::Select, 1060);
        CHECK(o.consume);
        CHECK(!o.selectShort);
    }

    // 7) SELECT+START: hareket yok, hiçbir şey yutulmaz.
    {
        ButtonGestures g;
        g.setHomeVisible(false);
        CHECK(!g.press(Btn::Select, 0).consume);
        GestureOut o = g.press(Btn::Start, 100);
        CHECK(!o.consume);
        CHECK(!o.home);
        CHECK(!o.quickSettings);
        CHECK(!g.pending());
        CHECK(!g.tick(1000).home);
        CHECK(!g.tick(1000).quickSettings);
        o = g.release(Btn::Select, 1100);
        CHECK(!o.consume);
        CHECK(!o.selectShort);
        o = g.release(Btn::Start, 1200);
        CHECK(!o.consume);
        CHECK(!o.startShort);

        // Ana ekranda da kombinasyon iki tuşu da iletir.
        g.setHomeVisible(true);
        CHECK(g.press(Btn::Select, 2000).consume);
        o = g.press(Btn::Start, 2100);
        CHECK(!o.consume);
        CHECK(!o.quickSettings);
        o = g.release(Btn::Select, 2200);
        CHECK(!o.consume);
        CHECK(!o.selectShort);
        o = g.release(Btn::Start, 2300);
        CHECK(!o.consume);
        CHECK(!o.startShort);
        CHECK(!g.tick(3000).quickSettings);
    }

    // 8) Meta+L: kilit sinyali, basış ve bırakış yutulur.
    {
        ButtonGestures g;
        g.setHomeVisible(false);
        GestureOut o = g.press(Btn::Lock, 0);
        CHECK(o.consume);
        CHECK(o.lock);
        CHECK(!g.pending());
        o = g.release(Btn::Lock, 50);
        CHECK(o.consume);
        CHECK(!o.lock);
    }

    std::printf("gestures_test: ok\n");
    return 0;
}
