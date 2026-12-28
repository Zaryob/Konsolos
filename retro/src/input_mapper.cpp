#include "input_mapper.h"

#include "libretro.h"

#include <algorithm>
#include <set>
#include <utility>

namespace {

struct KeyName {
    const char *name;
    uint32_t code;
};

// Supported names from linux/input-event-codes.h.
const KeyName kKeyNames[] = {
    {"KEY_ESC", 1},
    {"KEY_1", 2}, {"KEY_2", 3}, {"KEY_3", 4}, {"KEY_4", 5}, {"KEY_5", 6},
    {"KEY_6", 7}, {"KEY_7", 8}, {"KEY_8", 9}, {"KEY_9", 10}, {"KEY_0", 11},
    {"KEY_MINUS", 12}, {"KEY_EQUAL", 13}, {"KEY_BACKSPACE", 14}, {"KEY_TAB", 15},
    {"KEY_Q", 16}, {"KEY_W", 17}, {"KEY_E", 18}, {"KEY_R", 19}, {"KEY_T", 20},
    {"KEY_Y", 21}, {"KEY_U", 22}, {"KEY_I", 23}, {"KEY_O", 24}, {"KEY_P", 25},
    {"KEY_LEFTBRACE", 26}, {"KEY_RIGHTBRACE", 27}, {"KEY_ENTER", 28},
    {"KEY_LEFTCTRL", 29}, {"KEY_A", 30}, {"KEY_S", 31}, {"KEY_D", 32},
    {"KEY_F", 33}, {"KEY_G", 34}, {"KEY_H", 35}, {"KEY_J", 36}, {"KEY_K", 37},
    {"KEY_L", 38}, {"KEY_SEMICOLON", 39}, {"KEY_APOSTROPHE", 40},
    {"KEY_GRAVE", 41}, {"KEY_LEFTSHIFT", 42}, {"KEY_BACKSLASH", 43},
    {"KEY_Z", 44}, {"KEY_X", 45}, {"KEY_C", 46}, {"KEY_V", 47}, {"KEY_B", 48},
    {"KEY_N", 49}, {"KEY_M", 50}, {"KEY_COMMA", 51}, {"KEY_DOT", 52},
    {"KEY_SLASH", 53}, {"KEY_RIGHTSHIFT", 54},
    {"KEY_LEFTALT", 56}, {"KEY_SPACE", 57}, {"KEY_CAPSLOCK", 58},
    {"KEY_F1", 59}, {"KEY_F2", 60}, {"KEY_F3", 61}, {"KEY_F4", 62},
    {"KEY_F5", 63}, {"KEY_F6", 64}, {"KEY_F7", 65}, {"KEY_F8", 66},
    {"KEY_F9", 67}, {"KEY_F10", 68}, {"KEY_F11", 87}, {"KEY_F12", 88},
    {"KEY_RIGHTCTRL", 97}, {"KEY_SYSRQ", 99}, {"KEY_RIGHTALT", 100},
    {"KEY_HOME", 102}, {"KEY_UP", 103}, {"KEY_PAGEUP", 104}, {"KEY_LEFT", 105},
    {"KEY_RIGHT", 106}, {"KEY_END", 107}, {"KEY_DOWN", 108},
    {"KEY_PAGEDOWN", 109}, {"KEY_INSERT", 110}, {"KEY_DELETE", 111},
    {"KEY_PAUSE", 119}, {"KEY_LEFTMETA", 125}, {"KEY_RIGHTMETA", 126},
    {"KEY_COMPOSE", 127}, {"KEY_PRINT", 210},
};

struct ButtonName {
    const char *name;
    unsigned id;
};

const ButtonName kButtonNames[] = {
    {"UP", RETRO_DEVICE_ID_JOYPAD_UP},
    {"DOWN", RETRO_DEVICE_ID_JOYPAD_DOWN},
    {"LEFT", RETRO_DEVICE_ID_JOYPAD_LEFT},
    {"RIGHT", RETRO_DEVICE_ID_JOYPAD_RIGHT},
    {"A", RETRO_DEVICE_ID_JOYPAD_A},
    {"B", RETRO_DEVICE_ID_JOYPAD_B},
    {"X", RETRO_DEVICE_ID_JOYPAD_X},
    {"Y", RETRO_DEVICE_ID_JOYPAD_Y},
    {"L", RETRO_DEVICE_ID_JOYPAD_L},
    {"R", RETRO_DEVICE_ID_JOYPAD_R},
    {"L2", RETRO_DEVICE_ID_JOYPAD_L2},
    {"R2", RETRO_DEVICE_ID_JOYPAD_R2},
    {"L3", RETRO_DEVICE_ID_JOYPAD_L3},
    {"R3", RETRO_DEVICE_ID_JOYPAD_R3},
    {"START", RETRO_DEVICE_ID_JOYPAD_START},
    {"SELECT", RETRO_DEVICE_ID_JOYPAD_SELECT},
};

struct AnalogName {
    const char *name;
    unsigned index;
    unsigned id;
    int16_t sign;
};

// libretro analogue Y: up is negative, down is positive.
const AnalogName kAnalogNames[] = {
    {"LSTICK_UP", RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, -1},
    {"LSTICK_DOWN", RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, 1},
    {"LSTICK_LEFT", RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, -1},
    {"LSTICK_RIGHT", RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, 1},
    {"RSTICK_UP", RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y, -1},
    {"RSTICK_DOWN", RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y, 1},
    {"RSTICK_LEFT", RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X, -1},
    {"RSTICK_RIGHT", RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X, 1},
};

} // namespace

namespace konsolos {

bool evdevCodeFromName(const std::string &name, uint32_t *code)
{
    for (const KeyName &k : kKeyNames) {
        if (name == k.name) {
            if (code) *code = k.code;
            return true;
        }
    }
    // Decimal evdev code ("119").
    if (name.empty() || name.size() > 9)
        return false;
    uint32_t value = 0;
    for (char c : name) {
        if (c < '0' || c > '9')
            return false;
        value = value * 10 + uint32_t(c - '0');
    }
    if (code) *code = value;
    return true;
}

std::string evdevNameFromCode(uint32_t code)
{
    for (const KeyName &k : kKeyNames) {
        if (k.code == code)
            return k.name;
    }
    return {};
}

bool retroButtonFromName(const std::string &name, unsigned *id)
{
    for (const ButtonName &b : kButtonNames) {
        if (name == b.name) {
            if (id) *id = b.id;
            return true;
        }
    }
    return false;
}

bool analogTargetFromName(const std::string &name, unsigned *index, unsigned *id, int16_t *sign)
{
    for (const AnalogName &a : kAnalogNames) {
        if (name == a.name) {
            if (index) *index = a.index;
            if (id) *id = a.id;
            if (sign) *sign = a.sign;
            return true;
        }
    }
    return false;
}

bool isButtonName(const std::string &name)
{
    return retroButtonFromName(name, nullptr) || analogTargetFromName(name, nullptr, nullptr, nullptr);
}

InputMapper::InputMapper(Sink &sink, int holdMs, int minPressMs)
    : m_sink(sink), m_holdMs(holdMs), m_minPressMs(minPressMs)
{
}

void InputMapper::setMap(std::unordered_map<uint32_t, unsigned> map)
{
    m_map = std::move(map);
    m_keys.clear();
}

void InputMapper::setAnalogMap(std::unordered_map<uint32_t, AnalogTarget> map)
{
    m_analogMap = std::move(map);
    m_analogDown.clear();
}

bool InputMapper::isMenuButton(unsigned id)
{
    return id == RETRO_DEVICE_ID_JOYPAD_SELECT || id == RETRO_DEVICE_ID_JOYPAD_START;
}

bool InputMapper::otherMenuDown(uint32_t code, unsigned id) const
{
    for (const auto &kv : m_keys) {
        if (kv.first == code || !kv.second.down)
            continue;
        // SELECT on the device and SELECT on a controller are not the two buttons.
        if (isMenuButton(kv.second.id) && kv.second.id != id)
            return true;
    }
    return false;
}

void InputMapper::doCombo()
{
    // Cancel pending/release, release sent keys, suppress only physically held keys.
    for (auto &kv : m_keys) {
        Key &k = kv.second;
        if (!isMenuButton(k.id))
            continue;
        k.pending = false;
        k.releaseSet = false;
        if (k.sent) {
            m_sink.setButton(k.id, false);
            k.sent = false;
        }
        if (k.down)
            k.suppressed = true;
    }
    m_sink.toggleMenu();
}

bool InputMapper::takeSelect()
{
    bool held = false;
    for (auto &kv : m_keys) {
        Key &k = kv.second;
        if (k.id != RETRO_DEVICE_ID_JOYPAD_SELECT || !k.down)
            continue;
        held = true;
        k.pending = false;
        k.releaseSet = false;
        k.suppressed = true;
        if (k.sent) {
            m_sink.setButton(k.id, false);
            k.sent = false;
        }
    }
    return held;
}

void InputMapper::endShortcuts()
{
    for (auto &kv : m_keys) {
        Key &k = kv.second;
        if (!k.shortcut)
            continue;
        k.shortcut = false;
        m_sink.shortcut(k.id == RETRO_DEVICE_ID_JOYPAD_LEFT ? Shortcut::Rewind : Shortcut::FastForward, false);
    }
}

void InputMapper::releaseSent()
{
    endShortcuts();
    for (auto &kv : m_keys) {
        Key &k = kv.second;
        k.pending = false;
        k.releaseSet = false;   // planned release is sent immediately
        if (k.sent) {
            m_sink.setButton(k.id, false);
            k.sent = false;
        }
    }
}

void InputMapper::applyAnalog(unsigned index, unsigned id)
{
    // The axis value comes from all pressed keys: opposite directions cancel out.
    int total = 0;
    for (const auto &kv : m_analogDown) {
        if (!kv.second)
            continue;
        auto a = m_analogMap.find(kv.first);
        if (a == m_analogMap.end())
            continue;
        if (a->second.index != index || a->second.id != id)
            continue;
        total += int(a->second.sign) * 0x7fff;
    }
    total = std::clamp(total, -0x7fff, 0x7fff);
    m_sink.setAnalog(index, id, int16_t(total));
}

void InputMapper::releaseAnalog()
{
    bool released = false;
    for (auto &kv : m_analogDown) {
        if (!kv.second)
            continue;
        kv.second = false;
        released = true;
    }
    if (!released)
        return;
    std::set<std::pair<unsigned, unsigned>> axes;
    for (const auto &kv : m_analogMap)
        axes.insert({kv.second.index, kv.second.id});
    for (const auto &ax : axes)
        m_sink.setAnalog(ax.first, ax.second, 0);
}

bool InputMapper::keyEvent(uint32_t evdevCode, bool down, int64_t nowMs)
{
    auto analog = m_analogMap.find(evdevCode);
    if (analog != m_analogMap.end()) {
        const AnalogTarget &t = analog->second;
        if (m_menuOpen) {
            m_analogDown[evdevCode] = false;   // released when the menu opened
            return false;                      // the key goes to the QML menu
        }
        bool &state = m_analogDown[evdevCode];
        if (down == state)
            return true;                       // repeat
        state = down;
        applyAnalog(t.index, t.id);
        return true;
    }

    auto mapped = m_map.find(evdevCode);
    if (mapped == m_map.end())
        return false;
    const unsigned id = mapped->second;
    const bool menuButton = isMenuButton(id);

    Key &k = m_keys[evdevCode];
    k.id = id;

    if (k.suppressed) {
        if (!down) {
            k.suppressed = false;
            k.down = false;
            if (id == RETRO_DEVICE_ID_JOYPAD_SELECT)
                endShortcuts();
        }
        return true;
    }

    if (!menuButton) {
        if (down) {
            k.down = true;
            if (m_menuOpen)
                return false;   // key goes to the QML menu
            if (k.shortcut)
                return true;
            if ((id == RETRO_DEVICE_ID_JOYPAD_LEFT || id == RETRO_DEVICE_ID_JOYPAD_RIGHT) && !k.sent
                && takeSelect()) {
                k.shortcut = true;
                m_sink.shortcut(id == RETRO_DEVICE_ID_JOYPAD_LEFT ? Shortcut::Rewind : Shortcut::FastForward, true);
                return true;
            }
            if (!k.sent) {
                m_sink.setButton(id, true);
                k.sent = true;
            }
            return true;
        }
        k.down = false;
        if (k.shortcut) {
            k.shortcut = false;
            m_sink.shortcut(id == RETRO_DEVICE_ID_JOYPAD_LEFT ? Shortcut::Rewind : Shortcut::FastForward, false);
            return true;
        }
        if (m_menuOpen) {
            if (k.sent) {
                m_sink.setButton(id, false);
                k.sent = false;
            }
            return false;       // release also goes to the QML menu
        }
        if (k.sent) {
            m_sink.setButton(id, false);
            k.sent = false;
        }
        return true;
    }

    if (down) {
        if (k.down)
            return true;        // repeat, caller should filter
        k.down = true;
        if (m_menuOpen) {
            if (otherMenuDown(evdevCode, id)) {
                doCombo();
                return true;
            }
            return false;       // a lone SELECT/START does not reach the game
        }
        if (k.releaseSet) {
            k.releaseSet = false;   // cancel release, keep key held
            return true;
        }
        if (k.sent)
            return true;
        if (otherMenuDown(evdevCode, id)) {
            doCombo();
            return true;
        }
        k.pending = true;
        k.pendingAt = nowMs + m_holdMs;
        return true;
    }

    k.down = false;
    if (m_menuOpen)
        return false;
    if (k.pending) {
        // Short tap: the core polls once per frame, keep it down for minPressMs.
        k.pending = false;
        m_sink.setButton(id, true);
        k.sent = true;
        k.releaseAt = nowMs + m_minPressMs;
        k.releaseSet = true;
        return true;
    }
    if (k.sent) {
        m_sink.setButton(id, false);
        k.sent = false;
    }
    return true;
}

void InputMapper::tick(int64_t nowMs)
{
    for (auto &kv : m_keys) {
        Key &k = kv.second;
        if (k.pending && nowMs >= k.pendingAt) {
            k.pending = false;
            if (!k.sent) {
                m_sink.setButton(k.id, true);
                k.sent = true;
            }
        }
        if (k.releaseSet && nowMs >= k.releaseAt) {
            k.releaseSet = false;
            if (k.sent) {
                m_sink.setButton(k.id, false);
                k.sent = false;
            }
        }
    }
}

void InputMapper::setMenuOpen(bool open)
{
    m_menuOpen = open;
    if (open) {
        releaseSent();
        releaseAnalog();
    }
}

void InputMapper::releaseAll()
{
    for (auto &kv : m_keys) {
        if (kv.second.down)
            kv.second.suppressed = true;
    }
    releaseSent();
    releaseAnalog();
}

bool InputMapper::hasPending() const
{
    for (const auto &kv : m_keys) {
        if (kv.second.pending || kv.second.releaseSet)
            return true;
    }
    return false;
}

} // namespace konsolos
