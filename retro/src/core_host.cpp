#include "core_host.h"

#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

namespace pt35 {

CoreHost *CoreHost::s_active = nullptr;

// ---------- TripleBuffer ----------

void TripleBuffer::publish()
{
    std::lock_guard<std::mutex> g(m_lock);
    std::swap(m_back, m_ready);
    m_fresh = true;
}

bool TripleBuffer::takeLatest(VideoFrame &out)
{
    {
        std::lock_guard<std::mutex> g(m_lock);
        if (!m_fresh)
            return false;
        std::swap(m_ready, m_front);
        m_fresh = false;
    }
    out = m_frames[m_front];  // MVP: kopya; ileride doğrudan doku yüklemesi
    return true;
}

// ---------- CoreHost ----------

CoreHost::CoreHost() : m_audio(48000 * 2 / 2) {}  // ~0,5 sn stereo
CoreHost::~CoreHost() { unload(); }

template <typename T> bool CoreHost::sym(T &fn, const char *name)
{
    fn = reinterpret_cast<T>(dlsym(m_lib, name));
    return fn != nullptr;
}

bool CoreHost::loadCore(const std::string &soPath, std::string *error)
{
    m_lib = dlopen(soPath.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!m_lib) {
        if (error) *error = dlerror();
        return false;
    }
    bool ok = sym(f_init, "retro_init") && sym(f_deinit, "retro_deinit")
        && sym(f_api_version, "retro_api_version")
        && sym(f_get_system_info, "retro_get_system_info")
        && sym(f_get_system_av_info, "retro_get_system_av_info")
        && sym(f_set_environment, "retro_set_environment")
        && sym(f_set_video_refresh, "retro_set_video_refresh")
        && sym(f_set_audio_sample, "retro_set_audio_sample")
        && sym(f_set_audio_sample_batch, "retro_set_audio_sample_batch")
        && sym(f_set_input_poll, "retro_set_input_poll")
        && sym(f_set_input_state, "retro_set_input_state")
        && sym(f_run, "retro_run") && sym(f_load_game, "retro_load_game")
        && sym(f_unload_game, "retro_unload_game")
        && sym(f_serialize_size, "retro_serialize_size")
        && sym(f_serialize, "retro_serialize")
        && sym(f_unserialize, "retro_unserialize")
        && sym(f_get_memory_data, "retro_get_memory_data")
        && sym(f_get_memory_size, "retro_get_memory_size");
    if (!ok) {
        if (error) *error = "çekirdekte eksik retro_* işlevi";
        dlclose(m_lib);
        m_lib = nullptr;
        return false;
    }
    if (f_api_version() != RETRO_API_VERSION) {
        if (error) *error = "beklenmeyen libretro API sürümü";
        dlclose(m_lib);
        m_lib = nullptr;
        return false;
    }

    s_active = this;
    f_set_environment(&CoreHost::envThunk);
    f_set_video_refresh(&CoreHost::videoThunk);
    f_set_audio_sample(&CoreHost::audioSampleThunk);
    f_set_audio_sample_batch(&CoreHost::audioBatchThunk);
    f_set_input_poll(&CoreHost::inputPollThunk);
    f_set_input_state(&CoreHost::inputStateThunk);
    f_init();
    f_get_system_info(&m_sysInfo);
    return true;
}

bool CoreHost::loadGame(const std::string &romPath, std::string *error)
{
    retro_game_info info{};
    retro_game_info *infoPtr = nullptr;
    if (!romPath.empty()) {
        info.path = romPath.c_str();
        if (!m_sysInfo.need_fullpath) {
            std::ifstream in(romPath, std::ios::binary);
            if (!in) {
                if (error) *error = "oyun dosyası okunamadı";
                return false;
            }
            m_romData.assign(std::istreambuf_iterator<char>(in), {});
            info.data = m_romData.data();
            info.size = m_romData.size();
        }
        infoPtr = &info;
    }
    if (!f_load_game(infoPtr)) {
        if (error) *error = "çekirdek oyunu yüklemedi";
        return false;
    }
    f_get_system_av_info(&m_avInfo);
    m_gameLoaded = true;
    return true;
}

void CoreHost::runFrame()
{
    if (m_gameLoaded)
        f_run();
}

void CoreHost::unload()
{
    if (!m_lib)
        return;
    if (m_gameLoaded)
        f_unload_game();
    m_gameLoaded = false;
    f_deinit();
    dlclose(m_lib);
    m_lib = nullptr;
    if (s_active == this)
        s_active = nullptr;
}

void CoreHost::setDirectories(const std::string &system, const std::string &saves)
{
    m_systemDir = system;
    m_saveDir = saves;
}

void CoreHost::setButton(unsigned id, bool pressed)
{
    if (id > RETRO_DEVICE_ID_JOYPAD_R3)
        return;
    uint16_t bit = uint16_t(1u << id);
    if (pressed)
        m_buttons.fetch_or(bit);
    else
        m_buttons.fetch_and(uint16_t(~bit));
}

// ---------- Ortam istekleri ----------

bool CoreHost::environment(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        auto fmt = *static_cast<const retro_pixel_format *>(data);
        if (fmt != RETRO_PIXEL_FORMAT_0RGB1555 && fmt != RETRO_PIXEL_FORMAT_XRGB8888
            && fmt != RETRO_PIXEL_FORMAT_RGB565)
            return false;
        m_pixelFormat = fmt;
        return true;
    }
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *static_cast<const char **>(data) = m_systemDir.c_str();
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *static_cast<const char **>(data) = m_saveDir.c_str();
        return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *static_cast<bool *>(data) = true;
        return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        static_cast<retro_log_callback *>(data)->log = &CoreHost::logThunk;
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES: {
        // "Açıklama; değer1|değer2|..." biçimi: ilk değer varsayılan.
        std::lock_guard<std::mutex> g(m_optLock);
        for (auto *v = static_cast<const retro_variable *>(data); v && v->key; ++v) {
            std::string spec = v->value ? v->value : "";
            auto semi = spec.find("; ");
            std::string values = semi == std::string::npos ? spec : spec.substr(semi + 2);
            m_options.emplace(v->key, values.substr(0, values.find('|')));
        }
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        auto *v = static_cast<retro_variable *>(data);
        std::lock_guard<std::mutex> g(m_optLock);
        auto it = m_options.find(v->key ? v->key : "");
        if (it == m_options.end())
            return false;
        v->value = it->second.c_str();
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: {
        std::lock_guard<std::mutex> g(m_optLock);
        *static_cast<bool *>(data) = m_optionsDirty;
        m_optionsDirty = false;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
        return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        m_avInfo.geometry = *static_cast<const retro_game_geometry *>(data);
        return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        m_avInfo = *static_cast<const retro_system_av_info *>(data);
        return true;
    default:
        // Desteklenmeyen istek: günlüğe yaz, false döndür (API'ye uygun).
        std::fprintf(stderr, "pt35-retro: desteklenmeyen ortam isteği %u\n",
                     cmd & ~RETRO_ENVIRONMENT_EXPERIMENTAL);
        return false;
    }
}

// ---------- Görüntü ----------

static inline uint32_t from565(uint16_t p)
{
    uint32_t r = (p >> 11) & 0x1f, g = (p >> 5) & 0x3f, b = p & 0x1f;
    return (r << 19 | r << 14 & 0x70000) | (g << 10 | g << 4 & 0x300) | (b << 3 | b >> 2);
}

static inline uint32_t from1555(uint16_t p)
{
    uint32_t r = (p >> 10) & 0x1f, g = (p >> 5) & 0x1f, b = p & 0x1f;
    return (r << 19 | r << 14 & 0x70000) | (g << 11 | g << 6 & 0x700) | (b << 3 | b >> 2);
}

void CoreHost::video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (!data)  // aynı kare (GET_CAN_DUPE): ekrandaki kare kalır
        return;
    // RETRO_HW_FRAME_BUFFER_VALID burada ele alınmıyor: GPU çekirdekleri MVP dışında.
    VideoFrame &f = m_video.backBuffer();
    f.width = w;
    f.height = h;
    f.pixels.resize(size_t(w) * h);
    auto *src = static_cast<const uint8_t *>(data);
    for (unsigned y = 0; y < h; ++y) {
        uint32_t *dst = f.pixels.data() + size_t(y) * w;
        const uint8_t *row = src + y * pitch;
        switch (m_pixelFormat) {
        case RETRO_PIXEL_FORMAT_XRGB8888:
            std::memcpy(dst, row, size_t(w) * 4);
            break;
        case RETRO_PIXEL_FORMAT_RGB565:
            for (unsigned x = 0; x < w; ++x)
                dst[x] = from565(reinterpret_cast<const uint16_t *>(row)[x]);
            break;
        default:
            for (unsigned x = 0; x < w; ++x)
                dst[x] = from1555(reinterpret_cast<const uint16_t *>(row)[x]);
            break;
        }
    }
    ++f.serial;
    m_video.publish();
}

// ---------- Ses ----------

void CoreHost::pushAudio(const int16_t *data, size_t frames)
{
    std::lock_guard<std::mutex> g(m_audioLock);
    const size_t cap = m_audio.size();
    for (size_t i = 0; i < frames * 2; ++i) {
        size_t next = (m_audioWrite + 1) % cap;
        if (next == m_audioRead)  // dolu: en eski örneği at (DRC devredeyken olmamalı)
            m_audioRead = (m_audioRead + 1) % cap;
        m_audio[m_audioWrite] = data[i];
        m_audioWrite = next;
    }
}

size_t CoreHost::drainAudio(int16_t *out, size_t maxFrames)
{
    std::lock_guard<std::mutex> g(m_audioLock);
    const size_t cap = m_audio.size();
    size_t n = 0;
    while (n < maxFrames * 2 && m_audioRead != m_audioWrite) {
        out[n++] = m_audio[m_audioRead];
        m_audioRead = (m_audioRead + 1) % cap;
    }
    return n / 2;
}

// ---------- Kayıtlar ----------

std::vector<uint8_t> CoreHost::saveState()
{
    std::vector<uint8_t> buf(f_serialize_size());
    if (buf.empty() || !f_serialize(buf.data(), buf.size()))
        buf.clear();
    return buf;
}

bool CoreHost::loadState(const std::vector<uint8_t> &data)
{
    return !data.empty() && f_unserialize(data.data(), data.size());
}

static bool writeAtomically(const std::string &path, const void *data, size_t size)
{
    const std::string tmp = path + ".tmp";
    int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0)
        return false;
    bool ok = ::write(fd, data, size) == ssize_t(size) && ::fsync(fd) == 0;
    ok = (::close(fd) == 0) && ok;
    return ok && ::rename(tmp.c_str(), path.c_str()) == 0;
}

bool CoreHost::writeSram(const std::string &path)
{
    void *mem = f_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t size = f_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!mem || size == 0)
        return true;  // bu oyunun pil kaydı yok
    return writeAtomically(path, mem, size);
}

bool CoreHost::readSram(const std::string &path)
{
    void *mem = f_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t size = f_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!mem || size == 0)
        return true;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    in.read(static_cast<char *>(mem), std::streamsize(size));
    return true;
}

std::map<std::string, std::string> CoreHost::options() const
{
    std::lock_guard<std::mutex> g(m_optLock);
    return m_options;
}

void CoreHost::setOption(const std::string &key, const std::string &value)
{
    std::lock_guard<std::mutex> g(m_optLock);
    m_options[key] = value;
    m_optionsDirty = true;
}

// ---------- Statik geri çağrılar ----------

bool CoreHost::envThunk(unsigned cmd, void *data)
{
    return s_active && s_active->environment(cmd, data);
}

void CoreHost::videoThunk(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (s_active) s_active->video(data, w, h, pitch);
}

void CoreHost::audioSampleThunk(int16_t l, int16_t r)
{
    int16_t s[2] = {l, r};
    if (s_active) s_active->pushAudio(s, 1);
}

size_t CoreHost::audioBatchThunk(const int16_t *data, size_t frames)
{
    if (s_active) s_active->pushAudio(data, frames);
    return frames;
}

void CoreHost::inputPollThunk() {}

int16_t CoreHost::inputStateThunk(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)index;
    if (!s_active || port != 0 || device != RETRO_DEVICE_JOYPAD)
        return 0;
    uint16_t b = s_active->m_buttons.load();
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
        return int16_t(b);
    return (b >> id) & 1;
}

void CoreHost::logThunk(enum retro_log_level level, const char *fmt, ...)
{
    static const char *names[] = {"debug", "info", "warn", "error"};
    std::fprintf(stderr, "[çekirdek %s] ", names[level < 4 ? level : 3]);
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(stderr, fmt, ap);
    va_end(ap);
}

} // namespace pt35
