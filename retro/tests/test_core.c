/* A small test core for konsolos-retro (runs without a game).
 * Draws a 256x240 XRGB8888 frame; the frame counter is in the first pixel, and the
 * second pixel is red while A is pressed. The SRAM changes only while A is pressed.
 * Pixels 2 and 3 are the buttons of player 1 and 2, pixels 4 to 7 the sticks of player 1,
 * pixel 8 is the sum of the cheat codes.
 * Supports 8 KB of SRAM and save states. With KONSOLOS_TEST_DISKS=1 it offers disc
 * control with three discs. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libretro.h"

#define W 256
#define H 240
#define RATE 32040.0
#define FPS 60.0
#define DISKS 3

static uint32_t fb[W * H];
static uint8_t sram[8192];
static uint8_t ram[2048];   /* byte 1 is 1 while A is pressed */
static uint32_t frame_count;
static uint32_t cheats;
static double audio_frac;
static bool options_v2;
static retro_environment_t env;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_cb;
static retro_input_poll_t poll_cb;
static retro_input_state_t input_cb;

/* Disc control: reported only when the environment variable is set */
static unsigned disk_index;
static bool disk_ejected;

static bool disk_set_eject(bool ejected)
{
    disk_ejected = ejected;
    return true;
}

static bool disk_get_eject(void)
{
    return disk_ejected;
}

static unsigned disk_get_index(void)
{
    return disk_index;
}

static bool disk_set_index(unsigned index)
{
    if (index >= DISKS)
        return false;
    disk_index = index;
    return true;
}

static unsigned disk_num_images(void)
{
    return DISKS;
}

static bool disk_label(unsigned index, char *label, size_t len)
{
    if (index >= 2 || !label || len == 0)
        return false;
    snprintf(label, len, "Konsolos Disk %u", index + 1);
    return true;
}

static struct retro_disk_control_ext_callback test_disks = {
    .set_eject_state = disk_set_eject,
    .get_eject_state = disk_get_eject,
    .get_image_index = disk_get_index,
    .set_image_index = disk_set_index,
    .get_num_images = disk_num_images,
    .get_image_label = disk_label,
};

/* Options: a category and one option (v2) */
static struct retro_core_option_v2_category test_categories[] = {
    { "konsolos_test_cat", "Display", "Display options" },
    { NULL, NULL, NULL },
};

static struct retro_core_option_v2_definition test_definitions[] = {
    { .key = "konsolos_test_color",
      .desc = "Zemin rengi",
      .info = "Arka plan rengi",
      .category_key = "konsolos_test_cat",
      .values = { { "blue", "Blue" }, { "green", "Green" }, { NULL, NULL } },
      .default_value = "blue" },
    { 0 },
};

static struct retro_core_options_v2 test_options = {
    test_categories,
    test_definitions,
};

static struct retro_input_descriptor test_inputs[] = {
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A, "Jump" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B, "Run" },
    { 0, 0, 0, 0, NULL },
};

unsigned retro_api_version(void) { return RETRO_API_VERSION; }

void retro_set_environment(retro_environment_t cb)
{
    bool yes = true;
    unsigned version = 0;
    env = cb;
    cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, (void *)&yes);
    options_v2 = cb(RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION, (void *)&version) && version >= 2;
    if (options_v2)
        cb(RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2, (void *)&test_options);

    if (getenv("KONSOLOS_TEST_DISKS")) {
        version = 0;
        if (cb(RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION, (void *)&version)
            && version >= 1)
            cb(RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE, (void *)&test_disks);
    }
}

void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { input_cb = cb; }
/* Like the Atari 2600 core: the names of the buttons come with the controller. */
void retro_set_controller_port_device(unsigned p, unsigned d)
{
    if (p == 0 && d == RETRO_DEVICE_JOYPAD)
        env(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS, (void *)test_inputs);
}

void retro_init(void)
{
    uint64_t quirks = 0;
    frame_count = 0;
    cheats = 0;
    disk_index = 0;
    disk_ejected = false;
    memset(sram, 0, sizeof sram);
    if (!env)
        return;
    /* No limits on states: the menu's slots stay enabled */
    env(RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS, (void *)&quirks);
}

void retro_deinit(void) {}

void retro_get_system_info(struct retro_system_info *info)
{
    memset(info, 0, sizeof *info);
    info->library_name = "konsolos-test";
    info->library_version = "1";
    info->valid_extensions = "";
    info->need_fullpath = false;
}

void retro_get_system_av_info(struct retro_system_av_info *info)
{
    memset(info, 0, sizeof *info);
    info->geometry.base_width = W;
    info->geometry.base_height = H;
    info->geometry.max_width = W;
    info->geometry.max_height = H;
    info->geometry.aspect_ratio = 4.0f / 3.0f;
    info->timing.fps = FPS;
    info->timing.sample_rate = RATE;
}

bool retro_load_game(const struct retro_game_info *game)
{
    enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_XRGB8888;
    struct retro_variable vars[] = {
        { "konsolos_test_color", "Colour; blue|green" },
        { NULL, NULL },
    };
    (void)game;
    if (!env(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, (void *)&fmt))
        return false;
    if (!options_v2)
        env(RETRO_ENVIRONMENT_SET_VARIABLES, (void *)vars);
    if (getenv("KONSOLOS_TEST_MAP")) {
        /* The first is mirrored every 0x800 below 0x2000; line 8 of the second is not connected. */
        struct retro_memory_descriptor areas[] = {
            { .ptr = ram, .start = 0x0000, .select = 0xe000, .disconnect = 0x1800, .len = 0x800 },
            { .ptr = sram, .offset = 16, .start = 0x6000, .select = 0xe000, .disconnect = 0x0100, .len = 0x1000 },
            { .ptr = sram, .start = 0x10000, .len = 0x40 },
        };
        struct retro_memory_map map = { areas, 3 };
        env(RETRO_ENVIRONMENT_SET_MEMORY_MAPS, &map);
    }
    return true;
}

bool retro_load_game_special(unsigned t, const struct retro_game_info *g, size_t n) { (void)t; (void)g; (void)n; return false; }
void retro_unload_game(void) {}
void retro_reset(void) { frame_count = 0; }
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }

void retro_run(void)
{
    struct retro_variable var = { "konsolos_test_color", NULL };
    bool updated = false;
    uint32_t bg = 0x000020ff;
    int16_t audio[2 * 600];
    size_t frames;
    int i;

    poll_cb();
    /* Pending option changes are applied here */
    env(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, (void *)&updated);
    if (env(RETRO_ENVIRONMENT_GET_VARIABLE, (void *)&var) && var.value && strcmp(var.value, "green") == 0)
        bg = 0x0000a000;
    for (i = 0; i < W * H; ++i)
        fb[i] = bg;
    fb[0] = frame_count;
    if (input_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A)) {
        fb[1] = 0x00ff0000;
        /* The SRAM changes only while A is pressed, so its hash stays the same otherwise */
        memcpy(sram, &frame_count, sizeof frame_count);
    }
    for (i = 0; i < 2; ++i)
        fb[2 + i] = (uint16_t)input_cb((unsigned)i, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK);
    for (i = 0; i < 4; ++i)
        fb[4 + i] = (uint16_t)input_cb(0, RETRO_DEVICE_ANALOG, (unsigned)i / 2, (unsigned)i % 2);
    fb[8] = cheats;
    ram[1] = (uint8_t)(fb[2] >> RETRO_DEVICE_ID_JOYPAD_A & 1);
    ++frame_count;
    video_cb(fb, W, H, W * sizeof(uint32_t));

    /* RATE/FPS samples per frame (534); accumulates the fraction */
    audio_frac += RATE / FPS;
    frames = (size_t)audio_frac;
    audio_frac -= (double)frames;
    memset(audio, 0, sizeof audio);
    audio_cb(audio, frames);
}

size_t retro_serialize_size(void) { return sizeof frame_count; }
bool retro_serialize(void *data, size_t size)
{
    if (size < sizeof frame_count) return false;
    memcpy(data, &frame_count, sizeof frame_count);
    return true;
}
bool retro_unserialize(const void *data, size_t size)
{
    if (size < sizeof frame_count) return false;
    memcpy(&frame_count, data, sizeof frame_count);
    return true;
}
void retro_cheat_reset(void) { cheats = 0; }
/* A code is a number; the core adds them up. */
void retro_cheat_set(unsigned i, bool e, const char *c) { (void)i; if (e) cheats += (uint32_t)strtoul(c, NULL, 16); }
void *retro_get_memory_data(unsigned id)
{
    return id == RETRO_MEMORY_SAVE_RAM ? (void *)sram : id == RETRO_MEMORY_SYSTEM_RAM ? (void *)ram : NULL;
}
size_t retro_get_memory_size(unsigned id)
{
    return id == RETRO_MEMORY_SAVE_RAM ? sizeof sram : id == RETRO_MEMORY_SYSTEM_RAM ? sizeof ram : 0;
}
