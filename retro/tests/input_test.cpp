// InputMapper tests: SELECT+START, 60 ms hold, short tap, focus loss (no Qt).
#include "input_mapper.h"
#include "libretro.h"

#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

namespace {

struct Recorder : konsolos::InputMapper::Sink {
    struct Ev {
        int64_t t;
        unsigned id;
        bool down;
    };

    struct AxisEv {
        int64_t t;
        unsigned index;
        unsigned id;
        int16_t value;
    };

    std::vector<Ev> ev;
    std::vector<AxisEv> ax;
    int toggles = 0;
    std::vector<std::pair<bool, bool>> shortcuts;   // rewind?, on?
    int64_t now = 0;

    void setButton(unsigned id, bool down) override { ev.push_back({now, id, down}); }

    void setAnalog(unsigned index, unsigned id, int16_t value) override
    {
        ax.push_back({now, index, id, value});
    }

    void toggleMenu() override { ++toggles; }
    void shortcut(konsolos::InputMapper::Shortcut which, bool on) override
    {
        shortcuts.push_back({which == konsolos::InputMapper::Shortcut::Rewind, on});
    }

    void clear() { ev.clear(); ax.clear(); }

    size_t count(unsigned id, bool down) const
    {
        size_t n = 0;
        for (const Ev &e : ev)
            if (e.id == id && e.down == down)
                ++n;
        return n;
    }

    int16_t axis(unsigned index, unsigned id) const
    {
        for (auto it = ax.rbegin(); it != ax.rend(); ++it) {
            if (it->index == index && it->id == id)
                return it->value;
        }
        return 0;
    }
};

constexpr unsigned kUp = RETRO_DEVICE_ID_JOYPAD_UP;
constexpr unsigned kA = RETRO_DEVICE_ID_JOYPAD_A;
constexpr unsigned kRight = RETRO_DEVICE_ID_JOYPAD_RIGHT;
constexpr unsigned kStart = RETRO_DEVICE_ID_JOYPAD_START;
constexpr unsigned kSelect = RETRO_DEVICE_ID_JOYPAD_SELECT;

constexpr unsigned kLeftStick = RETRO_DEVICE_INDEX_ANALOG_LEFT;
constexpr unsigned kRightStick = RETRO_DEVICE_INDEX_ANALOG_RIGHT;

} // namespace

int main()
{
    // 1) Names and numbers.
    {
        uint32_t code = 0;
        CHECK(konsolos::evdevCodeFromName("KEY_PAUSE", &code) && code == 119);
        CHECK(konsolos::evdevCodeFromName("KEY_SYSRQ", &code) && code == 99);
        CHECK(konsolos::evdevCodeFromName("KEY_A", &code) && code == 30);
        CHECK(konsolos::evdevCodeFromName("KEY_F12", &code) && code == 88);
        CHECK(konsolos::evdevCodeFromName("KEY_PRINT", &code) && code == 210);
        CHECK(konsolos::evdevCodeFromName("119", &code) && code == 119);
        CHECK(!konsolos::evdevCodeFromName("KEY_NOPE", &code));

        unsigned id = 0;
        CHECK(konsolos::retroButtonFromName("START", &id) && id == kStart);
        CHECK(konsolos::retroButtonFromName("SELECT", &id) && id == kSelect);
        CHECK(konsolos::retroButtonFromName("R2", &id) && id == RETRO_DEVICE_ID_JOYPAD_R2);
        CHECK(!konsolos::retroButtonFromName("Z", &id));
    }

    // 1b) SELECT held with an arrow: neither reaches the game, however long SELECT was held.
    {
        constexpr unsigned kLeft = RETRO_DEVICE_ID_JOYPAD_LEFT;
        for (const int64_t wait : {20, 500}) {
            Recorder rec;
            konsolos::InputMapper m(rec);
            m.setMap({{99u, kSelect}, {105u, kLeft}, {106u, kRight}, {30u, kA}, {119u, kStart}});
            m.keyEvent(99, true, 0);
            m.tick(wait);
            CHECK(m.keyEvent(105, true, wait));
            CHECK(rec.shortcuts.size() == 1 && rec.shortcuts[0] == std::make_pair(true, true));
            CHECK(m.keyEvent(105, false, wait + 300));
            CHECK(rec.shortcuts.size() == 2 && rec.shortcuts[1] == std::make_pair(true, false));
            // Again, and the other way, without letting go of SELECT.
            CHECK(m.keyEvent(106, true, wait + 400));
            CHECK(rec.shortcuts.back() == std::make_pair(false, true));
            // Letting go of SELECT first ends it too.
            CHECK(m.keyEvent(99, false, wait + 500));
            CHECK(rec.shortcuts.size() == 4 && rec.shortcuts.back() == std::make_pair(false, false));
            m.keyEvent(106, false, wait + 600);
            m.tick(wait + 1000);
            CHECK(rec.shortcuts.size() == 4);
            CHECK(rec.count(kLeft, true) == 0 && rec.count(kRight, true) == 0);
            CHECK(rec.count(kSelect, true) == rec.count(kSelect, false));
            CHECK(rec.count(kSelect, true) == (wait > 60 ? 1u : 0u));
            // On its own an arrow is an arrow again.
            m.keyEvent(105, true, 3000);
            CHECK(rec.count(kLeft, true) == 1);
            m.keyEvent(105, false, 3050);
        }
        // The menu ends it.
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{99u, kSelect}, {105u, kLeft}, {119u, kStart}});
        m.keyEvent(99, true, 0);
        m.keyEvent(105, true, 100);
        m.keyEvent(119, true, 200);
        CHECK(rec.toggles == 1);
        m.setMenuOpen(true);
        CHECK(rec.shortcuts.size() == 2 && !rec.shortcuts.back().second);
    }

    // 2) Normal key: immediate press/release.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{30u, kA}});
        rec.now = 0;
        CHECK(m.keyEvent(30, true, 0));
        CHECK(rec.ev.size() == 1 && rec.ev[0].id == kA && rec.ev[0].down);
        CHECK(!m.hasPending());
        rec.now = 100;
        CHECK(m.keyEvent(30, false, 100));
        CHECK(rec.ev.size() == 2 && rec.ev[1].id == kA && !rec.ev[1].down);
    }

    // 3) START alone: 60 ms hold.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{119u, kStart}});
        CHECK(m.keyEvent(119, true, 0));
        CHECK(rec.ev.empty());
        CHECK(m.hasPending());
        rec.now = 59;
        m.tick(59);
        CHECK(rec.ev.empty());
        rec.now = 60;
        m.tick(60);
        CHECK(rec.ev.size() == 1 && rec.ev[0].id == kStart && rec.ev[0].down);
        CHECK(rec.ev[0].t == 60);
        rec.now = 200;
        CHECK(m.keyEvent(119, false, 200));
        CHECK(rec.ev.size() == 2 && !rec.ev[1].down && rec.ev[1].t == 200);
    }

    // 4) START short tap: keep down for at least 34 ms.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{119u, kStart}});
        CHECK(m.keyEvent(119, true, 0));
        rec.now = 20;
        CHECK(m.keyEvent(119, false, 20));
        CHECK(rec.ev.size() == 1 && rec.ev[0].down && rec.ev[0].t == 20);
        CHECK(m.hasPending());
        rec.now = 53;
        m.tick(53);
        CHECK(rec.ev.size() == 1);
        rec.now = 54;
        m.tick(54);
        CHECK(rec.ev.size() == 2 && !rec.ev[1].down && rec.ev[1].t == 54);
        CHECK(!m.hasPending());
    }

    // 5) SELECT+START: menu opens, no game key is sent.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{99u, kSelect}, {119u, kStart}});
        CHECK(m.keyEvent(99, true, 0));
        CHECK(rec.ev.empty());
        CHECK(m.keyEvent(119, true, 30));
        CHECK(rec.toggles == 1);
        CHECK(rec.ev.empty());
        rec.now = 100;
        CHECK(m.keyEvent(99, false, 100));
        rec.now = 110;
        CHECK(m.keyEvent(119, false, 110));
        CHECK(rec.ev.empty());
        rec.now = 500;
        m.tick(500);
        CHECK(rec.ev.empty());
        CHECK(!m.hasPending());
    }

    // 6) START after SELECT was sent: SELECT is released, menu opens.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{99u, kSelect}, {119u, kStart}});
        CHECK(m.keyEvent(99, true, 0));
        rec.now = 60;
        m.tick(60);
        CHECK(rec.ev.size() == 1 && rec.ev[0].id == kSelect && rec.ev[0].down);
        rec.now = 200;
        CHECK(m.keyEvent(119, true, 200));
        CHECK(rec.toggles == 1);
        CHECK(rec.ev.size() == 2 && rec.ev[1].id == kSelect && !rec.ev[1].down);
        CHECK(rec.count(kStart, true) == 0);
        CHECK(rec.count(kStart, false) == 0);
    }

    // 7) Menu open: only SELECT+START are active.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{30u, kA}, {99u, kSelect}, {119u, kStart}});
        CHECK(m.keyEvent(30, true, 0));
        CHECK(rec.ev.size() == 1 && rec.ev[0].id == kA && rec.ev[0].down);
        rec.now = 10;
        m.setMenuOpen(true);
        CHECK(rec.ev.size() == 2 && rec.ev[1].id == kA && !rec.ev[1].down);
        rec.clear();
        CHECK(!m.keyEvent(30, true, 20));
        CHECK(!m.keyEvent(30, false, 30));
        CHECK(rec.ev.empty());
        CHECK(!m.keyEvent(99, true, 40));
        CHECK(rec.ev.empty());
        CHECK(m.keyEvent(119, true, 50));
        CHECK(rec.toggles == 1);
        CHECK(rec.ev.empty());
        CHECK(m.keyEvent(99, false, 60));
        CHECK(m.keyEvent(119, false, 70));
        CHECK(rec.ev.empty());
    }

    // 8) releaseAll: held keys are released, following releases are swallowed.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{30u, kA}, {106u, kRight}});
        CHECK(m.keyEvent(30, true, 0));
        CHECK(m.keyEvent(106, true, 10));
        CHECK(rec.ev.size() == 2);
        rec.now = 20;
        m.releaseAll();
        CHECK(rec.ev.size() == 4);
        CHECK(rec.count(kA, false) == 1);
        CHECK(rec.count(kRight, false) == 1);
        CHECK(!m.hasPending());
        rec.clear();
        rec.now = 100;
        CHECK(m.keyEvent(30, false, 100));
        CHECK(rec.ev.empty());
        CHECK(m.keyEvent(106, false, 110));
        CHECK(rec.ev.empty());
    }

    // 9) Unmapped key.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{30u, kA}});
        CHECK(!m.keyEvent(77, true, 0));
        CHECK(!m.keyEvent(77, false, 10));
        CHECK(rec.ev.empty());
        CHECK(!m.hasPending());
        (void)kUp;
    }

    // 10) Menu-open release of a non-menu key must clear the physical state.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{106u, kRight}});
        rec.now = 0;
        CHECK(m.keyEvent(106, true, 0));
        CHECK(rec.count(kRight, true) == 1);
        CHECK(rec.count(kRight, false) == 0);

        rec.now = 10;
        m.setMenuOpen(true);
        CHECK(rec.count(kRight, false) == 1);
        rec.clear();

        rec.now = 20;
        CHECK(!m.keyEvent(106, false, 20));
        CHECK(rec.ev.empty());

        rec.now = 30;
        m.setMenuOpen(false);
        rec.now = 40;
        m.releaseAll();
        CHECK(rec.ev.empty());

        rec.now = 50;
        CHECK(m.keyEvent(106, true, 50));
        CHECK(rec.count(kRight, true) == 1);
        CHECK(rec.ev.back().id == kRight && rec.ev.back().down);
    }

    // 11) Combo suppresses only menu keys that are physically down.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setMap({{99u, kSelect}, {119u, kStart}, {28u, kStart}});

        CHECK(m.keyEvent(99, true, 0));
        rec.now = 10;
        CHECK(m.keyEvent(119, true, 10));
        CHECK(rec.toggles == 1);
        CHECK(rec.ev.empty());

        rec.now = 20;
        CHECK(m.keyEvent(99, false, 20));
        rec.now = 30;
        CHECK(m.keyEvent(119, false, 30));

        rec.now = 40;
        m.setMenuOpen(false);
        rec.clear();

        rec.now = 50;
        CHECK(m.keyEvent(28, true, 50));
        CHECK(rec.ev.empty());
        rec.now = 109;
        m.tick(109);
        CHECK(rec.ev.empty());
        rec.now = 110;
        m.tick(110);
        CHECK(rec.count(kStart, true) == 1);
        CHECK(rec.ev.size() == 1 && rec.ev[0].id == kStart && rec.ev[0].down);
    }

    // 12) Analogue Y: up is negative, down is positive.
    {
        unsigned index = 0;
        unsigned id = 0;
        int16_t sign = 0;
        CHECK(konsolos::analogTargetFromName("LSTICK_UP", &index, &id, &sign));
        CHECK(index == kLeftStick && id == RETRO_DEVICE_ID_ANALOG_Y && sign < 0);
        CHECK(konsolos::analogTargetFromName("LSTICK_DOWN", &index, &id, &sign));
        CHECK(index == kLeftStick && id == RETRO_DEVICE_ID_ANALOG_Y && sign > 0);
        CHECK(konsolos::analogTargetFromName("RSTICK_UP", &index, &id, &sign));
        CHECK(index == kRightStick && id == RETRO_DEVICE_ID_ANALOG_Y && sign < 0);
        CHECK(konsolos::analogTargetFromName("RSTICK_DOWN", &index, &id, &sign));
        CHECK(index == kRightStick && id == RETRO_DEVICE_ID_ANALOG_Y && sign > 0);
        CHECK(konsolos::analogTargetFromName("LSTICK_LEFT", &index, &id, &sign));
        CHECK(id == RETRO_DEVICE_ID_ANALOG_X && sign < 0);
    }

    // 13) A stick key sends a signed axis value.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setAnalogMap({{17u, {kLeftStick, RETRO_DEVICE_ID_ANALOG_Y, -1}}});
        CHECK(m.keyEvent(17, true, 0));
        CHECK(rec.axis(kLeftStick, RETRO_DEVICE_ID_ANALOG_Y) == -0x7fff);
        CHECK(m.keyEvent(17, false, 10));
        CHECK(rec.axis(kLeftStick, RETRO_DEVICE_ID_ANALOG_Y) == 0);
    }

    // 14) Opposite stick keys cancel out; when one is released the other remains.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setAnalogMap({{105u, {kLeftStick, RETRO_DEVICE_ID_ANALOG_X, -1}},
                        {106u, {kLeftStick, RETRO_DEVICE_ID_ANALOG_X, 1}}});
        CHECK(m.keyEvent(105, true, 0));
        CHECK(rec.axis(kLeftStick, RETRO_DEVICE_ID_ANALOG_X) == -0x7fff);
        CHECK(m.keyEvent(106, true, 10));
        CHECK(rec.axis(kLeftStick, RETRO_DEVICE_ID_ANALOG_X) == 0);
        CHECK(m.keyEvent(105, false, 20));
        CHECK(rec.axis(kLeftStick, RETRO_DEVICE_ID_ANALOG_X) == 0x7fff);
        CHECK(m.keyEvent(106, false, 30));
        CHECK(rec.axis(kLeftStick, RETRO_DEVICE_ID_ANALOG_X) == 0);
    }

    // 15) While the menu is open, stick keys do not reach the game.
    {
        Recorder rec;
        konsolos::InputMapper m(rec);
        m.setAnalogMap({{17u, {kLeftStick, RETRO_DEVICE_ID_ANALOG_Y, -1}}});
        CHECK(m.keyEvent(17, true, 0));
        CHECK(rec.axis(kLeftStick, RETRO_DEVICE_ID_ANALOG_Y) == -0x7fff);
        rec.now = 10;
        m.setMenuOpen(true);
        CHECK(rec.axis(kLeftStick, RETRO_DEVICE_ID_ANALOG_Y) == 0);
        rec.clear();
        CHECK(!m.keyEvent(17, false, 20));
        CHECK(rec.ax.empty());
        CHECK(!m.keyEvent(17, true, 30));
        CHECK(rec.ax.empty());
    }

    std::printf("input_test: ok\n");
    return 0;
}
