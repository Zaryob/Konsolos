/* konsolos-retro için küçük test çekirdeği (oyunsuz çalışır).
 * 256x240 XRGB8888 kare çizer; kare sayacı ilk pikselde, A basılıyken
 * ikinci piksel kırmızı. SRAM yalnızca A basılıyken değişir.
 * 8 KB SRAM ve durum kaydı destekler. */
#include <stdint.h>
#include <string.h>
#include "libretro.h"

#define W 256
#define H 240
#define RATE 32040.0
#define FPS 60.0

static uint32_t fb[W * H];
static uint8_t sram[8192];
static uint32_t frame_count;
static double audio_frac;
static bool options_v2;
static retro_environment_t env;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_cb;
static retro_input_poll_t poll_cb;
static retro_input_state_t input_cb;

/* Ayarlar: kategori + tek seçenek (v2) */
static struct retro_core_option_v2_category test_categories[] = {
    { "konsolos_test_cat", "Görüntü", "Görüntü ile ilgili ayarlar" },
    { NULL, NULL, NULL },
};

static struct retro_core_option_v2_definition test_definitions[] = {
    { .key = "konsolos_test_color",
      .desc = "Zemin rengi",
      .info = "Arka plan rengi",
      .category_key = "konsolos_test_cat",
      .values = { { "mavi", "Mavi" }, { "yesil", "Yeşil" }, { NULL, NULL } },
      .default_value = "mavi" },
    { 0 },
};

static struct retro_core_options_v2 test_options = {
    test_categories,
    test_definitions,
};

static struct retro_input_descriptor test_inputs[] = {
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A, "Zıpla" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B, "Koş" },
    { 0, 0, 0, 0, NULL },
};

unsigned retro_api_version(void) { return RETRO_API_VERSION; }

void retro_set_environment(retro_environment_t cb)
{
    bool yes = true;
    unsigned version = 0;
    env = cb;
    cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &yes);
    options_v2 = cb(RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION, &version) && version >= 2;
    if (options_v2)
        cb(RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2, &test_options);
}

void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { input_cb = cb; }
void retro_set_controller_port_device(unsigned p, unsigned d) { (void)p; (void)d; }

void retro_init(void)
{
    uint64_t quirks = 0;
    frame_count = 0;
    memset(sram, 0, sizeof sram);
    if (!env)
        return;
    env(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS, test_inputs);
    /* State sınırlaması yok: menü slotları açık kalır */
    env(RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS, &quirks);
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
        { "konsolos_test_color", "Renk; mavi|yesil" },
        { NULL, NULL },
    };
    (void)game;
    if (!env(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt))
        return false;
    if (!options_v2)
        env(RETRO_ENVIRONMENT_SET_VARIABLES, vars);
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
    /* Bekleyen ayar değişiklikleri burada uygulanır */
    env(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &updated);
    if (env(RETRO_ENVIRONMENT_GET_VARIABLE, &var) && var.value && strcmp(var.value, "yesil") == 0)
        bg = 0x0000a000;
    for (i = 0; i < W * H; ++i)
        fb[i] = bg;
    fb[0] = frame_count;
    if (input_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A)) {
        fb[1] = 0x00ff0000;
        /* SRAM yalnızca A basılıyken değişir: özet aynı kalır */
        memcpy(sram, &frame_count, sizeof frame_count);
    }
    ++frame_count;
    video_cb(fb, W, H, W * sizeof(uint32_t));

    /* Kare başına RATE/FPS örnek (534) — kesirli kısmı biriktir */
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
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned i, bool e, const char *c) { (void)i; (void)e; (void)c; }
void *retro_get_memory_data(unsigned id) { return id == RETRO_MEMORY_SAVE_RAM ? sram : NULL; }
size_t retro_get_memory_size(unsigned id) { return id == RETRO_MEMORY_SAVE_RAM ? sizeof sram : 0; }
