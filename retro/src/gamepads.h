// Controllers plugged in over USB or connected over Bluetooth, read with SDL, which knows
// the buttons of some hundreds of them. The first is player 1, together with the device's own
// buttons; the second is player 2.
#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <array>
#include <cstdint>

class Gamepads : public QObject {
    Q_OBJECT
public:
    static constexpr int kPlayers = 2;

    explicit Gamepads(QObject *parent = nullptr);
    ~Gamepads() override;

    // False if this build has no SDL or it cannot start; everything else then does nothing.
    bool start();
    // Reads what has happened since the last time. Called by a timer.
    void poll();

    int count() const;
    // The button that says yes in a menu: the one marked A, which Nintendo has on the right
    // and everybody else at the bottom. On a PlayStation controller it is the cross.
    unsigned confirmButton(int player) const;

signals:
    // id: RETRO_DEVICE_ID_JOYPAD_*, by position as on a Super Nintendo controller
    void button(int player, unsigned id, bool down);
    // index and id as in retro_input_state_t; for a trigger ANALOG_BUTTON and L2 or R2
    void axis(int player, unsigned index, unsigned id, qint16 value);
    // The middle button with the maker's sign on it
    void guidePressed();
    void connected(int player, const QString &name);
    // Sent after everything it held has been let go.
    void disconnected(int player, const QString &name);

private:
    struct Pad {
        void *device = nullptr;      // SDL_GameController
        int32_t instance = -1;
        QString name;
        bool nintendo = false;
        uint16_t held = 0;           // one bit per RETRO_DEVICE_ID_JOYPAD_*
        std::array<int16_t, 6> axes{};
    };

    void open(int deviceIndex);
    void openWaiting();
    void close(int32_t instance);
    void setHeld(int player, unsigned id, bool down);
    void setAxis(int player, int sdlAxis, int16_t value);
    int playerOf(int32_t instance) const;
    void tune();

    std::array<Pad, kPlayers> m_pads;
    QTimer m_timer;
    bool m_started = false;
};
