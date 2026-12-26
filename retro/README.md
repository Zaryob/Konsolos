# konsolos-retro

The libretro front end for the PocketTerm35: game library, core loading, sound, frame
timing for the 75 Hz screen, save states and battery saves, in-game menu. It runs cores
that draw on the CPU as well as on the graphics chip (OpenGL ES 3).

To install and play games: [Games and emulators](../docs/emulators.md).

## Files

| File | What it does |
| --- | --- |
| `src/core_host.*` | Core host without Qt: `dlopen`, `retro_*` calls, environment requests, frame queue, sound ring buffer, analogue input, disc changes, SRAM and save states |
| `src/hw_render.*` | Cores that draw on the graphics chip: an OpenGL ES context shared with the scene graph, a fixed target for the core, a ring of copies, fences |
| `src/frame_pacer.*` | Frame pacer without Qt: maps a 60-frame game to the 75 Hz screen as *Smooth* (blended) or *Sharp* |
| `src/atomic_file.*` | Writes that survive a power cut: temporary file, fsync, rename, directory fsync |
| `src/audio_pipeline.*` | Sound path without Qt: ring buffer, resampling, dynamic rate control |
| `src/audio_output.*` | QAudioSink or a null output |
| `src/resampler_speex.cpp` | speexdsp resampler (if found; otherwise the built-in cubic one) |
| `src/session.*` | Emulation thread (the core is loaded, run and unloaded here), pausing, save/load, the SELECT+START menu key, `input.json` |
| `src/key_layout.*` | Which key is which button: `input.json`, the layout of the system, then what the user changed for the system and for the game |
| `src/app_controller.*` | Switches between the library and game sessions; a new Session per game, dlclose on exit |
| `src/game_library.*` | Finds cores and games, reads .info, favourites, recently played, play time |
| `src/ui_setup.*` | Sets up the QML engine and the key filter |
| `src/paths.h` | Shared data directory |
| `src/input_mapper.*` | Input mapper without Qt: key names (`KEY_PAUSE`), analogue sticks, the SELECT+START menu combination, a 60 ms wait for SELECT or START alone, releasing keys when focus is lost |
| `src/retro_view.*` | Draws the game frame in the Qt Quick scene; integer, aspect or stretched scaling |
| `qml/Main.qml` | The window; switches between the library screens and the game layer |
| `qml/SystemsScreen.qml`, `qml/GamesScreen.qml` | The systems and games screens |
| `qml/SystemIcon.qml` | Console icons, drawn as vector paths |
| `qml/PauseOverlay.qml` | The pause menu: save/load, disc, game settings |
| `qml/KeysScreen.qml` | The Buttons screen of the game settings |
| `config/input.json` | Linux key name (`KEY_…`) or evtest number → libretro button (the defaults were measured on the device with `evtest`; `~/.config/konsolos/retro/input.json` takes precedence) |
| `tests/test_core.c`, `tests/test_hw_core.c` | Small test cores that need no game: one draws on the CPU, one with OpenGL ES |
| `tests/host_test.cpp` | Runs the host with the test core, without Qt |
| `tests/audio_test.cpp` | Sound path test |
| `tests/input_test.cpp` | Input mapper test |
| `tests/keys_test.cpp` | The layers of the key layout and the Buttons screen |
| `tests/session_test.cpp` | Session test (offscreen): slots, thumbnails, JSON, version warning, automatic slot, SRAM |
| `tests/pacer_test.cpp` | Frame pacer, with jittery clocks |
| `tests/hw_test.cpp` | The graphics path end to end; skipped without OpenGL ES |
| `tests/library_test.cpp` | Library test |
| `tests/app_test.cpp` | Opening a game, saving and leaving in one process |
| `tests/ui_test.cpp` | Keyboard navigation through the QML screens, end to end |
| `tests/fceumm_test.cpp`, `tests/nes_rom.h` | FCEUmm test with a NES ROM it generates itself (`-DKONSOLOS_FCEUMM_CORE=...`) |
| `third_party/libretro/libretro.h` | Header from the libretro-common repository (MIT) |

## Building

Qt 6.8 LTS or later (Raspberry Pi OS Trixie ships 6.8).

```sh
sudo apt install cmake g++ pkg-config libspeexdsp-dev qt6-base-dev qt6-declarative-dev qt6-multimedia-dev \
  qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-layouts \
  qml6-module-qtqml-workerscript
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

## Running

```sh
# Without arguments: the Systems screen (library mode)
./build/konsolos-retro

# Inside the shell, as a Wayland client
./build/konsolos-retro /path/fceumm_libretro.so ~/Games/nes/game.nes

# On its own, without the shell
./build/konsolos-retro -platform eglfs /path/fceumm_libretro.so ~/Games/nes/game.nes

# With the test core and no screen; takes a picture after 1.5 s and exits
QT_QPA_PLATFORM=offscreen KONSOLOS_SHOT=/tmp/game.png ./build/konsolos-retro ./build/konsolos_test_libretro.so
QT_QPA_PLATFORM=offscreen KONSOLOS_SHOT=/tmp/menu.png KONSOLOS_SHOT_MENU=1 ./build/konsolos-retro ./build/konsolos_test_libretro.so
```

- Games: `~/Games/<system>/` (nes, snes, gb, gbc, gba, md, psx, n64, dreamcast, psp, pce, sms, gg, ngp and more; full list in [emulators.md](../docs/emulators.md)). Covers are optional: `~/Games/<system>/covers/<game>.png`.
- Cores: `/usr/lib/konsolos/cores/` and `~/.local/share/konsolos/retro/cores/`, with their `.info` files next to them (or in `/usr/share/libretro/info/`); preferred core per system in `~/.config/konsolos/retro/cores.json`.
- Environment variables for development: `KONSOLOS_GAMES_DIR`, `KONSOLOS_CORE_DIRS`, `KONSOLOS_DATA_DIR`, `KONSOLOS_CONFIG_DIR`; for pictures without a screen: `KONSOLOS_SHOT_SCREEN=games`, `KONSOLOS_SHOT_PLAY=<index>`.

SELECT + START opens the menu. The arrow keys and Enter work in it; left and right choose a slot.
SELECT or START alone reaches the game after 60 ms. When the window loses focus (holding SELECT in the shell, Alt+Tab), pressed keys are released and the game pauses. On the device, the Alt+SysRq shortcuts are turned off by `system/sysctl/90-konsolos-sysrq.conf`.
`KONSOLOS_SCANCODE_OFFSET` overrides Qt's key code offset (8 on Wayland and 0 on EGLFS by default).
`KONSOLOS_AUDIO=null` selects the null output; `KONSOLOS_AUDIO_LOG=1` writes a sound log every 5 seconds.

## Saves

Everything is under `~/.local/share/konsolos/retro/`. Each file is written to a temporary file and put in place with fsync and rename.

| Path | Contents |
| --- | --- |
| `saves/<game>.srm` | Battery save; written every 30 seconds if it changed, and on exit |
| `states/<game>/slot1..3.state/.png/.json` | Save state slots, a 160×120 thumbnail, time and core version |
| `states/<game>/auto.*` | The "Save and exit" slot; the game continues from there when reopened |
| `system/` | BIOS files |

If the core's version differs from the one in the slot, loading stops with a version warning (`LoadVersionMismatch`). The core is called only from the emulation thread; saving and loading run there too, through a command queue.

## Input

In `input.json` a key can be bound to `A B X Y L R L2 R2 L3 R3 START SELECT UP DOWN LEFT RIGHT`, and for the analogue sticks to `LSTICK_UP`, `LSTICK_DOWN`, `LSTICK_LEFT`, `LSTICK_RIGHT` and `RSTICK_…`. Extra keys by default: `1` is L2, `2` is R2, `T F G H` are the right stick.

The Buttons screen in the game settings lists the buttons the core names. What is changed there is kept in `~/.config/konsolos/retro/buttons.json`, under `systems` for every game of a system and under `games` for one game; an entry has `keys` (the same names as in `input.json`) and `arrows` (`stick`, `dir` or `both`). A system can also have a layout of its own in `src/key_layout.cpp`; it is skipped when the user has an `input.json`.

For games in the `n64` and `dreamcast` folders the arrow keys drive the left stick, for `psp` the stick and the D-pad together. The **D-pad** row of the Buttons screen changes this.

## Settings

The `[retro]` group in `~/.config/konsolos/konsolos.conf`. The menu changes these; there is no need to edit them by hand.

| Key | Value |
| --- | --- |
| `motion` | `smooth` or `sharp` |
| `scale` | `0` integer, `1` aspect, `2` fill |
| `dpad\<system>` | `stick` or `dir`: what older versions stored for the arrow keys; still read when `buttons.json` says nothing |

## Cores that draw on the graphics chip

The Raspberry Pi 5 offers OpenGL ES 3.1. Cores that ask for OpenGL ES 2 or 3 are accepted; those that ask for desktop OpenGL or Vulkan are rejected. libretro's ready-made aarch64 builds for N64, Dreamcast and PSP use desktop OpenGL, so `konsolos-emulator` builds these on the device.

`hw_test` is skipped in a `ctest` run without a screen, because it needs a real context. To run it by hand, in `build/cmake/retro`:

```sh
# On the Pi's graphics chip, without touching the screen
echo '{"device":"/dev/dri/renderD128","headless":"640x480"}' > /tmp/headless.json
QT_QPA_PLATFORM=eglfs QT_QPA_EGLFS_INTEGRATION=eglfs_kms QT_QPA_EGLFS_KMS_CONFIG=/tmp/headless.json \
  QT_QPA_EGLFS_DISABLE_INPUT=1 KONSOLOS_AUDIO=null \
  ./hw_test ./konsolos_hw_test_libretro.so ./konsolos_test_libretro.so

# On a desktop
QT_QPA_PLATFORM=xcb QT_XCB_GL_INTEGRATION=xcb_egl KONSOLOS_AUDIO=null \
  xvfb-run -a ./hw_test ./konsolos_hw_test_libretro.so ./konsolos_test_libretro.so
```

## On the device

- FCEUmm runs our own generated NES ROMs on the PocketTerm35.
- The graphics path has run one game each with the Nintendo 64 (mupen64plus-next), Dreamcast (flycast) and PSP (PPSSPP) cores on the Pi's V3D driver.
- 3DO (opera) runs Road Rash. Its filmed clips are purple on the disc as well: ffmpeg decodes them to the same colours.

## Known gaps

- Emulation advances on a fixed clock and is not locked to the screen's vertical sync; `FramePacer` and the dynamic rate control of the sound make up the difference.
- There is no search across all games and no separate settings screen. Genre, year and number of players are not shown, and covers are added by hand.
- Cores that need Vulkan do not work.
