#include "gamepads.h"

#include "libretro.h"

#include <cstdio>
#include <cstdlib>

#ifdef KONSOLOS_HAVE_SDL
#define SDL_MAIN_HANDLED
#include <SDL.h>
#endif

namespace {

constexpr int kBusyMs = 4;       // a quarter of a frame
constexpr int kIdleMs = 1000;    // only looks for a new controller

#ifdef KONSOLOS_HAVE_SDL

// A worn stick does not rest exactly in the middle.
constexpr int kDeadZone = 3500;
// Triggers are also buttons; two limits, so that one held halfway does not flicker.
constexpr int kTriggerOn = 12000;
constexpr int kTriggerOff = 8000;

int retroId(int button)
{
    switch (button) {
    case SDL_CONTROLLER_BUTTON_A: return RETRO_DEVICE_ID_JOYPAD_B;
    case SDL_CONTROLLER_BUTTON_B: return RETRO_DEVICE_ID_JOYPAD_A;
    case SDL_CONTROLLER_BUTTON_X: return RETRO_DEVICE_ID_JOYPAD_Y;
    case SDL_CONTROLLER_BUTTON_Y: return RETRO_DEVICE_ID_JOYPAD_X;
    case SDL_CONTROLLER_BUTTON_BACK: return RETRO_DEVICE_ID_JOYPAD_SELECT;
    case SDL_CONTROLLER_BUTTON_START: return RETRO_DEVICE_ID_JOYPAD_START;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return RETRO_DEVICE_ID_JOYPAD_L3;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return RETRO_DEVICE_ID_JOYPAD_R3;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return RETRO_DEVICE_ID_JOYPAD_L;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return RETRO_DEVICE_ID_JOYPAD_R;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return RETRO_DEVICE_ID_JOYPAD_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return RETRO_DEVICE_ID_JOYPAD_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return RETRO_DEVICE_ID_JOYPAD_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return RETRO_DEVICE_ID_JOYPAD_RIGHT;
    default: return -1;
    }
}

bool isNintendo(SDL_GameController *pad)
{
    switch (SDL_GameControllerGetType(pad)) {
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return true;
    default:
        return false;
    }
}

#endif

} // namespace

Gamepads::Gamepads(QObject *parent) : QObject(parent)
{
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Gamepads::poll);
}

int Gamepads::count() const
{
    int n = 0;
    for (const Pad &pad : m_pads)
        n += pad.device != nullptr;
    return n;
}

unsigned Gamepads::confirmButton(int player) const
{
    const bool right = player >= 0 && player < kPlayers && m_pads[size_t(player)].nintendo;
    return right ? RETRO_DEVICE_ID_JOYPAD_A : RETRO_DEVICE_ID_JOYPAD_B;
}

int Gamepads::playerOf(int32_t instance) const
{
    for (int i = 0; i < kPlayers; ++i) {
        if (m_pads[size_t(i)].device && m_pads[size_t(i)].instance == instance)
            return i;
    }
    return -1;
}

void Gamepads::tune()
{
    m_timer.start(count() > 0 ? kBusyMs : kIdleMs);
}

void Gamepads::setHeld(int player, unsigned id, bool down)
{
    Pad &pad = m_pads[size_t(player)];
    const uint16_t bit = uint16_t(1u << id);
    if (bool(pad.held & bit) == down)
        return;
    pad.held = down ? uint16_t(pad.held | bit) : uint16_t(pad.held & ~bit);
    emit button(player, id, down);
}

#ifdef KONSOLOS_HAVE_SDL

Gamepads::~Gamepads()
{
    if (!m_started)
        return;
    for (Pad &pad : m_pads) {
        if (pad.device)
            SDL_GameControllerClose(static_cast<SDL_GameController *>(pad.device));
    }
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}

bool Gamepads::start()
{
    if (m_started)
        return true;
    SDL_SetMainReady();
    // The window is Qt's; without this SDL waits for one of its own to have the focus.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    // Buttons by position; confirmButton() takes care of what is written on them.
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        std::fprintf(stderr, "konsolos-retro: no controllers: %s\n", SDL_GetError());
        return false;
    }
    m_started = true;
    tune();
    poll();
    return true;
}

void Gamepads::open(int deviceIndex)
{
    if (!SDL_IsGameController(deviceIndex))
        return;
    if (playerOf(SDL_JoystickGetDeviceInstanceID(deviceIndex)) >= 0)
        return;
    int player = -1;
    for (int i = 0; i < kPlayers && player < 0; ++i) {
        if (!m_pads[size_t(i)].device)
            player = i;
    }
    if (player < 0)
        return;   // openWaiting() takes it when a place is free
    SDL_GameController *device = SDL_GameControllerOpen(deviceIndex);
    if (!device) {
        std::fprintf(stderr, "konsolos-retro: cannot open the controller: %s\n", SDL_GetError());
        return;
    }
    Pad pad;
    pad.device = device;
    pad.instance = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(device));
    pad.name = QString::fromUtf8(SDL_GameControllerName(device)).trimmed();
    pad.nintendo = isNintendo(device);
    SDL_GameControllerSetPlayerIndex(device, player);
    m_pads[size_t(player)] = pad;
    tune();
    emit connected(player, pad.name);
}

void Gamepads::openWaiting()
{
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
        open(i);
}

void Gamepads::close(int32_t instance)
{
    const int player = playerOf(instance);
    if (player < 0)
        return;
    for (unsigned id = 0; id <= RETRO_DEVICE_ID_JOYPAD_R3; ++id)
        setHeld(player, id, false);
    for (int axis = 0; axis < int(m_pads[size_t(player)].axes.size()); ++axis)
        setAxis(player, axis, 0);
    const QString name = m_pads[size_t(player)].name;
    SDL_GameControllerClose(static_cast<SDL_GameController *>(m_pads[size_t(player)].device));
    m_pads[size_t(player)] = Pad();
    tune();
    emit disconnected(player, name);
    openWaiting();
}

void Gamepads::setAxis(int player, int sdlAxis, int16_t value)
{
    if (sdlAxis < 0 || sdlAxis >= int(m_pads[size_t(player)].axes.size()))
        return;
    const bool trigger = sdlAxis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || sdlAxis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
    if (value == INT16_MIN)
        value = -INT16_MAX;   // so that it has the same size on both sides
    if (std::abs(int(value)) < (trigger ? 500 : kDeadZone))
        value = 0;
    int16_t &now = m_pads[size_t(player)].axes[size_t(sdlAxis)];
    if (now == value)
        return;
    now = value;
    if (trigger) {
        const unsigned id = sdlAxis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? RETRO_DEVICE_ID_JOYPAD_L2
                                                                       : RETRO_DEVICE_ID_JOYPAD_R2;
        if (value >= kTriggerOn)
            setHeld(player, id, true);
        else if (value <= kTriggerOff)
            setHeld(player, id, false);
        emit axis(player, RETRO_DEVICE_INDEX_ANALOG_BUTTON, id, value);
        return;
    }
    const bool left = sdlAxis == SDL_CONTROLLER_AXIS_LEFTX || sdlAxis == SDL_CONTROLLER_AXIS_LEFTY;
    const bool x = sdlAxis == SDL_CONTROLLER_AXIS_LEFTX || sdlAxis == SDL_CONTROLLER_AXIS_RIGHTX;
    emit axis(player, left ? RETRO_DEVICE_INDEX_ANALOG_LEFT : RETRO_DEVICE_INDEX_ANALOG_RIGHT,
              x ? RETRO_DEVICE_ID_ANALOG_X : RETRO_DEVICE_ID_ANALOG_Y, value);
}

void Gamepads::poll()
{
    if (!m_started)
        return;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_CONTROLLERDEVICEADDED:
            open(event.cdevice.which);
            break;
        case SDL_CONTROLLERDEVICEREMOVED:
            close(event.cdevice.which);
            break;
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP: {
            const int player = playerOf(event.cbutton.which);
            const int id = retroId(event.cbutton.button);
            const bool down = event.type == SDL_CONTROLLERBUTTONDOWN;
            if (player >= 0 && id >= 0)
                setHeld(player, unsigned(id), down);
            else if (player >= 0 && down && event.cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE)
                emit guidePressed();
            break;
        }
        case SDL_CONTROLLERAXISMOTION: {
            const int player = playerOf(event.caxis.which);
            if (player >= 0)
                setAxis(player, event.caxis.axis, event.caxis.value);
            break;
        }
        default:
            break;
        }
    }
}

#else // no SDL

Gamepads::~Gamepads() = default;
bool Gamepads::start() { return false; }
void Gamepads::poll() {}
void Gamepads::open(int) {}
void Gamepads::openWaiting() {}
void Gamepads::close(int32_t) {}
void Gamepads::setAxis(int, int, int16_t) {}

#endif
