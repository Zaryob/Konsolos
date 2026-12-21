// konsolos-retro: tuş eşleme ve SELECT+START menü mantığı (Qt'ye bağımlı değil).
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace konsolos {

// "KEY_PAUSE" -> 119, "119" -> 119; bilinmeyen adda false.
bool evdevCodeFromName(const std::string &name, uint32_t *code);

// "UP","DOWN","LEFT","RIGHT","A","B","X","Y","L","R","L2","R2","L3","R3",
// "START","SELECT" -> RETRO_DEVICE_ID_JOYPAD_*
bool retroButtonFromName(const std::string &name, unsigned *id);

class InputMapper {
public:
    struct Sink {                       // Session tarafından uygulanır
        virtual ~Sink() = default;
        virtual void setButton(unsigned id, bool down) = 0;
        virtual void toggleMenu() = 0;
    };

    explicit InputMapper(Sink &sink, int holdMs = 60, int minPressMs = 34);

    void setMap(std::unordered_map<uint32_t, unsigned> map);   // evdev kodu -> tuş kimliği

    // Tuş tüketildiyse true (eşlenmiş ve ele alınmış).
    bool keyEvent(uint32_t evdevCode, bool down, int64_t nowMs);

    void tick(int64_t nowMs);           // zamanı gelen bekleme/bırakmayı gönderir
    void setMenuOpen(bool open);
    void releaseAll();                  // oyuna gönderilenleri bırak, bekleyenleri düşür

    bool hasPending() const;            // tick() bekleyen bir şey var mı

private:
    struct Key {
        unsigned id = 0;
        bool down = false;              // fiziksel olarak basılı
        bool sent = false;              // oyuna "basılı" gönderildi
        bool pending = false;           // geciktirilmiş basış
        int64_t pendingAt = 0;
        bool releaseSet = false;        // planlı bırakma (kısa dokunuş)
        int64_t releaseAt = 0;
        bool suppressed = false;        // bırakılana kadar yut
    };

    static bool isMenuButton(unsigned id);
    bool otherMenuDown(uint32_t code) const;
    void doCombo();
    void releaseSent();                 // gönderileni bırak, bekleyenleri düşür

    Sink &m_sink;
    int m_holdMs;
    int m_minPressMs;
    bool m_menuOpen = false;
    std::unordered_map<uint32_t, unsigned> m_map;
    std::unordered_map<uint32_t, Key> m_keys;
};

} // namespace konsolos
