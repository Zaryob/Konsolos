// konsolos-retro: key mapping and the SELECT+START menu logic (does not depend on Qt).
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace konsolos {

// "KEY_PAUSE" -> 119, "119" -> 119; bilinmeyen adda false.
bool evdevCodeFromName(const std::string &name, uint32_t *code);
// 119 -> "KEY_PAUSE"; empty for a key without a name here.
std::string evdevNameFromCode(uint32_t code);

// "UP","DOWN","LEFT","RIGHT","A","B","X","Y","L","R","L2","R2","L3","R3",
// "START","SELECT" -> RETRO_DEVICE_ID_JOYPAD_*
bool retroButtonFromName(const std::string &name, unsigned *id);

// Names of analogue directions, such as "LSTICK_UP" and "RSTICK_LEFT".
bool analogTargetFromName(const std::string &name, unsigned *index, unsigned *id,
                          int16_t *sign);

// Codes for the buttons of a controller, outside the range of the keys. The left stick of a
// controller stands in for the arrows on systems without one, and has codes of its own, so
// that letting go of it does not let go of the arrows.
constexpr uint32_t kPadCode = 0x10000;
constexpr uint32_t kPadStickCode = 0x20000;

// Whether one of the two above knows it.
bool isButtonName(const std::string &name);

class InputMapper {
public:
    // SELECT held with an arrow; the game gets neither.
    enum class Shortcut { Rewind, FastForward };

    struct Sink {                       // implemented by Session
        virtual ~Sink() = default;
        virtual void setButton(unsigned id, bool down) = 0;
        virtual void setAnalog(unsigned index, unsigned id, int16_t value) = 0;
        virtual void toggleMenu() = 0;
        virtual void shortcut(Shortcut, bool /*on*/) {}
    };

    struct AnalogTarget {
        unsigned index = 0;
        unsigned id = 0;
        int16_t sign = 1;
    };

    explicit InputMapper(Sink &sink, int holdMs = 60, int minPressMs = 34);

    void setMap(std::unordered_map<uint32_t, unsigned> map);   // evdev code -> button id
    void setAnalogMap(std::unordered_map<uint32_t, AnalogTarget> map);

    // True if the key was consumed (mapped and handled).
    bool keyEvent(uint32_t evdevCode, bool down, int64_t nowMs);

    void tick(int64_t nowMs);           // sends presses and releases whose time has come
    void setMenuOpen(bool open);
    void releaseAll();                  // release what was sent to the game and drop what is waiting

    bool hasPending() const;            // whether tick() has anything waiting

private:
    struct Key {
        unsigned id = 0;
        bool down = false;              // physically pressed
        bool sent = false;              // sent to the game as pressed
        bool pending = false;           // delayed press
        int64_t pendingAt = 0;
        bool releaseSet = false;        // scheduled release (a short tap)
        int64_t releaseAt = 0;
        bool suppressed = false;        // swallow until released
        bool shortcut = false;          // holds a shortcut instead of the button
    };

    static bool isMenuButton(unsigned id);
    bool otherMenuDown(uint32_t code, unsigned id) const;
    void doCombo();
    bool takeSelect();                  // true if SELECT is held; the game no longer has it
    void endShortcuts();
    void releaseSent();                 // release what was sent, drop what is waiting
    void releaseAnalog();
    void applyAnalog(unsigned index, unsigned id);   // axis value from the pressed keys

    Sink &m_sink;
    int m_holdMs;
    int m_minPressMs;
    bool m_menuOpen = false;
    std::unordered_map<uint32_t, unsigned> m_map;
    std::unordered_map<uint32_t, AnalogTarget> m_analogMap;
    std::unordered_map<uint32_t, bool> m_analogDown;
    std::unordered_map<uint32_t, Key> m_keys;
};

} // namespace konsolos
