/* GPU test core: asks for RETRO_HW_CONTEXT_OPENGLES3. Clears every frame with a
 * colour derived from the frame number and draws a small mark in the top left corner
 * (scissor + clear). bottom_left_origin = true.
 *
 * Colour formula (hw_test calculates the same):
 *   level = 40 + ((frame / 2) % 140)   -> a shade of grey, one step every 2 frames
 *
 * System memory (RETRO_MEMORY_SYSTEM_RAM), 8 bytes:
 *   [0]     glGetError counter (saturating)
 *   [1..4]  number of the last frame that ran (uint32, little endian) */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "libretro.h"

#define W 320
#define H 240
#define FPS 60.0
#define RATE 32040.0
#define MARKER 16
#define CTRL_BYTES 8

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLboolean;

enum { GL_COLOR_BUFFER_BIT = 0x00004000, GL_SCISSOR_TEST = 0x0C11, GL_FRAMEBUFFER = 0x8D40, GL_NO_ERROR = 0 };

typedef void (*PFN_CLEARCOLOR)(float, float, float, float);
typedef void (*PFN_CLEAR)(GLenum);
typedef void (*PFN_ENABLE)(GLenum);
typedef void (*PFN_DISABLE)(GLenum);
typedef void (*PFN_SCISSOR)(GLint, GLint, GLsizei, GLsizei);
typedef void (*PFN_VIEWPORT)(GLint, GLint, GLsizei, GLsizei);
typedef GLenum (*PFN_GETERROR)(void);
typedef void (*PFN_BINDFRAMEBUFFER)(GLenum, GLuint);

static PFN_CLEARCOLOR glClearColor;
static PFN_CLEAR glClear;
static PFN_ENABLE glEnable;
static PFN_DISABLE glDisable;
static PFN_SCISSOR glScissor;
static PFN_VIEWPORT glViewport;
static PFN_GETERROR glGetError;
static PFN_BINDFRAMEBUFFER glBindFramebuffer;

static retro_environment_t env;
static struct retro_hw_render_callback hw;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_cb;
static retro_input_poll_t poll_cb;
static uint32_t frame_count;
static unsigned last_error_count;
static uint8_t ctrl[CTRL_BYTES];
/* Like many real cores, it asks for the target FBO once and stores it. */
static GLuint target_fbo;

unsigned retro_api_version(void) { return RETRO_API_VERSION; }

static void *get_proc(const char *name)
{
    return hw.get_proc_address ? (void *)hw.get_proc_address(name) : NULL;
}

static void context_reset(void);

void retro_set_environment(retro_environment_t cb)
{
    bool yes = true;
    env = cb;
    cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &yes);
}

void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { (void)cb; }
void retro_set_controller_port_device(unsigned p, unsigned d) { (void)p; (void)d; }

void retro_init(void)
{
    frame_count = 0;
    last_error_count = 0;
    memset(ctrl, 0, sizeof ctrl);
}

void retro_deinit(void) {}

void retro_get_system_info(struct retro_system_info *info)
{
    memset(info, 0, sizeof *info);
    info->library_name = "konsolos-hw-test";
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
    (void)game;
    if (!env)
        return false;

    memset(&hw, 0, sizeof hw);
    hw.context_type = RETRO_HW_CONTEXT_OPENGLES3;
    hw.depth = true;
    hw.stencil = true;
    hw.bottom_left_origin = true;
    hw.version_major = 3;
    hw.version_minor = 0;
    hw.context_reset = context_reset;
    /* get_current_framebuffer and get_proc_address are filled in by the front end. */
    return env(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw);
}

bool retro_load_game_special(unsigned t, const struct retro_game_info *g, size_t n) { (void)t; (void)g; (void)n; return false; }
void retro_unload_game(void) {}
void retro_reset(void) { frame_count = 0; }
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }

void retro_run(void)
{
    float level;
    GLenum err;

    poll_cb();

    level = (float)(40 + ((frame_count / 2) % 140)) / 255.0f;
    if (glClearColor) {
        glBindFramebuffer(GL_FRAMEBUFFER, target_fbo);
        glViewport(0, 0, W, H);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(level, level, level, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        /* The mark in the top left corner (with a bottom-left origin, top left = high y). */
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, H - MARKER, MARKER, MARKER);
        glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);

        err = glGetError ? glGetError() : GL_NO_ERROR;
        if (err != GL_NO_ERROR)
            ++last_error_count;
    }

    ++frame_count;
    ctrl[0] = last_error_count > 255 ? 255 : (uint8_t)last_error_count;
    memcpy(ctrl + 1, &frame_count, sizeof frame_count);

    video_cb(RETRO_HW_FRAME_BUFFER_VALID, W, H, 0);

    {
        int16_t audio[2 * 600];
        memset(audio, 0, sizeof audio);
        audio_cb(audio, 534);
    }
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

void *retro_get_memory_data(unsigned id)
{
    return id == RETRO_MEMORY_SYSTEM_RAM ? ctrl : NULL;
}

size_t retro_get_memory_size(unsigned id)
{
    return id == RETRO_MEMORY_SYSTEM_RAM ? sizeof ctrl : 0;
}

/* When the context is created, the core loads its GL functions. */
static void context_reset(void)
{
    glClearColor = (PFN_CLEARCOLOR)get_proc("glClearColor");
    glClear = (PFN_CLEAR)get_proc("glClear");
    glEnable = (PFN_ENABLE)get_proc("glEnable");
    glDisable = (PFN_DISABLE)get_proc("glDisable");
    glScissor = (PFN_SCISSOR)get_proc("glScissor");
    glViewport = (PFN_VIEWPORT)get_proc("glViewport");
    glGetError = (PFN_GETERROR)get_proc("glGetError");
    glBindFramebuffer = (PFN_BINDFRAMEBUFFER)get_proc("glBindFramebuffer");
    target_fbo = (GLuint)hw.get_current_framebuffer();
}
