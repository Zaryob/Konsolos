#include "input_mapper.h"

#include "libretro.h"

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

InputMapper::InputMapper(Sink &sink, int holdMs, int minPressMs)
    : m_sink(sink), m_holdMs(holdMs), m_minPressMs(minPressMs)
{
}

void InputMapper::setMap(std::unordered_map<uint32_t, unsigned> map)
{
    m_map = std::move(map);
    m_keys.clear();
}

bool InputMapper::isMenuButton(unsigned id)
{
    return id == RETRO_DEVICE_ID_JOYPAD_SELECT || id == RETRO_DEVICE_ID_JOYPAD_START;
}

bool InputMapper::otherMenuDown(uint32_t code) const
{
    for (const auto &kv : m_keys) {
        if (kv.first == code || !kv.second.down)
            continue;
        if (isMenuButton(kv.second.id))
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

void InputMapper::releaseSent()
{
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

bool InputMapper::keyEvent(uint32_t evdevCode, bool down, int64_t nowMs)
{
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
        }
        return true;
    }

    if (!menuButton) {
        if (down) {
            k.down = true;
            if (m_menuOpen)
                return false;   // key goes to the QML menu
            if (!k.sent) {
                m_sink.setButton(id, true);
                k.sent = true;
            }
            return true;
        }
        k.down = false;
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
            if (otherMenuDown(evdevCode)) {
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
        if (otherMenuDown(evdevCode)) {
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
    if (open)
        releaseSent();
}

void InputMapper::releaseAll()
{
    for (auto &kv : m_keys) {
        if (kv.second.down)
            kv.second.suppressed = true;
    }
    releaseSent();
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
