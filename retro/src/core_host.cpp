#include "core_host.h"
#include "atomic_file.h"

#include <dlfcn.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <utility>

namespace konsolos {

CoreHost *CoreHost::s_active = nullptr;

// ---------- TripleBuffer ----------

void TripleBuffer::publish()
{
    std::lock_guard<std::mutex> g(m_lock);
    m_back.serial += 1;
    m_back.time = std::chrono::steady_clock::now();
    if (m_queue.size() >= kQueueSize)
        m_queue.pop_front();       // the oldest frame is dropped
    m_queue.push_back(m_back);     // the write buffer is reused
    m_published = true;
}

bool TripleBuffer::takeLatest(VideoFrame &out)
{
    std::lock_guard<std::mutex> g(m_lock);
    if (m_queue.empty())
        return false;
    m_last = m_queue.back();
    out = std::move(m_queue.back());
    m_queue.clear();
    return true;
}

bool TripleBuffer::copyLatest(VideoFrame &out) const
{
    std::lock_guard<std::mutex> g(m_lock);
    if (!m_queue.empty()) {
        out = m_queue.back();
        return true;
    }
    if (!m_published)
        return false;
    out = m_last;
    return true;
}

std::vector<VideoFrame> TripleBuffer::takeFrames()
{
    std::lock_guard<std::mutex> g(m_lock);
    std::vector<VideoFrame> out;
    out.reserve(m_queue.size());
    while (!m_queue.empty()) {
        out.push_back(std::move(m_queue.front()));
        m_queue.pop_front();
    }
    if (!out.empty())
        m_last = out.back();
    return out;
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
        if (error) *error = "retro_* functions are missing from the core";
        dlclose(m_lib);
        m_lib = nullptr;
        return false;
    }
    if (f_api_version() != RETRO_API_VERSION) {
        if (error) *error = "unexpected libretro API version";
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
    sym(f_set_controller, "retro_set_controller_port_device");
    sym(f_cheat_reset, "retro_cheat_reset");
    sym(f_cheat_set, "retro_cheat_set");
    f_init();
    f_get_system_info(&m_sysInfo);
    return true;
}

bool CoreHost::loadGame(const std::string &romPath, std::string *error)
{
    m_hwActive = false;
    retro_game_info info{};
    retro_game_info *infoPtr = nullptr;
    if (!romPath.empty()) {
        info.path = romPath.c_str();
        if (!m_sysInfo.need_fullpath) {
            std::ifstream in(romPath, std::ios::binary);
            if (!in) {
                if (error) *error = "could not read the game file";
                return false;
            }
            m_romData.assign(std::istreambuf_iterator<char>(in), {});
            info.data = m_romData.data();
            info.size = m_romData.size();
        }
        infoPtr = &info;
    }
    if (!f_load_game(infoPtr)) {
        if (error) *error = "the core did not load the game";
        return false;
    }
    // A gamepad is what cores assume, but some (Atari 2600, 3DO) name their buttons only when told.
    if (f_set_controller)
        f_set_controller(0, RETRO_DEVICE_JOYPAD);
    f_get_system_av_info(&m_avInfo);
    m_gameLoaded = true;
    m_writtenDigest = 0;
    m_writtenDigestValid = false;
    return true;
}

bool CoreHost::beginHardware()
{
    if (!m_hwActive || !m_hwHost)
        return true;   // not a GPU core
    m_hwHost->makeCurrent();
    unsigned w = m_avInfo.geometry.max_width ? m_avInfo.geometry.max_width : 640;
    unsigned h = m_avInfo.geometry.max_height ? m_avInfo.geometry.max_height : 480;
    m_hwMaxW = w;
    m_hwMaxH = h;
    // If the targets cannot be created the session does not start: never run with FBO 0.
    if (!m_hwHost->createTargets(w, h))
        return false;
    m_hwHost->contextReset();
    return true;
}

void CoreHost::endHardware()
{
    if (!m_hwActive || !m_hwHost)
        return;
    m_hwHost->contextDestroy();
    m_hwHost->destroyTargets();
    m_hwHost->deactivate();
    m_hwHost->detachThread();
    m_hwActive = false;
}

void CoreHost::runFrame()
{
    if (m_hwActive && m_hwHost && m_hwResize.exchange(false)) {
        unsigned w = m_avInfo.geometry.max_width ? m_avInfo.geometry.max_width : 640;
        unsigned h = m_avInfo.geometry.max_height ? m_avInfo.geometry.max_height : 480;
        m_hwHost->makeCurrent();
        m_hwHost->contextDestroy();
        m_hwHost->destroyTargets();
        m_hwMaxW = w;
        m_hwMaxH = h;
        if (m_hwHost->createTargets(w, h))
            m_hwHost->contextReset();
        else
            std::fprintf(stderr, "konsolos-retro: could not recreate the GPU targets\n");
    }
    if (m_gameLoaded)
        f_run();
}

bool CoreHost::grabFrame(VideoFrame &out)
{
    if (m_hwActive && m_hwHost) {
        unsigned w = 0, h = 0;
        std::vector<uint32_t> px;
        if (!m_hwHost->readFrame(w, h, px) || w == 0 || h == 0)
            return false;
        out.pixels = std::move(px);
        out.width = w;
        out.height = h;
        return true;
    }
    return m_video.copyLatest(out);
}

void CoreHost::unload()
{
    if (!m_lib)
        return;
    if (m_gameLoaded)
        f_unload_game();
    m_gameLoaded = false;
    m_writtenDigest = 0;
    m_writtenDigestValid = false;
    f_deinit();
    dlclose(m_lib);
    m_lib = nullptr;
    f_diskEject = nullptr;
    f_diskEjected = nullptr;
    f_diskGetIndex = nullptr;
    f_diskSetIndex = nullptr;
    f_diskGetCount = nullptr;
    f_diskGetLabel = nullptr;
    m_diskPaths.clear();
    m_memoryMap.clear();
    m_hwActive = false;
    if (s_active == this)
        s_active = nullptr;
}

void CoreHost::setDirectories(const std::string &system, const std::string &saves)
{
    m_systemDir = system;
    m_saveDir = saves;
}

void CoreHost::setButton(unsigned id, bool pressed, unsigned player)
{
    if (id > RETRO_DEVICE_ID_JOYPAD_R3 || player >= kPlayers)
        return;
    Player &p = m_players[player];
    uint16_t bit = uint16_t(1u << id);
    if (pressed)
        p.buttons.fetch_or(bit);
    else
        p.buttons.fetch_and(uint16_t(~bit));
    if (id == RETRO_DEVICE_ID_JOYPAD_L2 || id == RETRO_DEVICE_ID_JOYPAD_R2)
        p.analogBtn[id].store(pressed ? 0x7fff : 0);
}

void CoreHost::setAnalog(unsigned index, unsigned id, int16_t value, unsigned player)
{
    if (player >= kPlayers)
        return;
    Player &p = m_players[player];
    if (index == RETRO_DEVICE_INDEX_ANALOG_LEFT || index == RETRO_DEVICE_INDEX_ANALOG_RIGHT) {
        const int i = index == RETRO_DEVICE_INDEX_ANALOG_LEFT ? 0 : 1;
        if (id == RETRO_DEVICE_ID_ANALOG_X)
            p.axisX[i].store(value);
        else if (id == RETRO_DEVICE_ID_ANALOG_Y)
            p.axisY[i].store(value);
    } else if (index == RETRO_DEVICE_INDEX_ANALOG_BUTTON) {
        if (id < 16)
            p.analogBtn[id].store(value);
    }
}

void CoreHost::releasePlayer(unsigned player)
{
    if (player >= kPlayers)
        return;
    Player &p = m_players[player];
    p.buttons.store(0);
    for (auto *axes : {p.axisX, p.axisY}) {
        axes[0].store(0);
        axes[1].store(0);
    }
    for (auto &value : p.analogBtn)
        value.store(0);
}

void CoreHost::setCheats(const std::vector<std::string> &codes)
{
    if (!m_gameLoaded || !f_cheat_reset || !f_cheat_set)
        return;
    f_cheat_reset();
    for (size_t i = 0; i < codes.size(); ++i)
        f_cheat_set(unsigned(i), true, codes[i].c_str());
}

std::vector<uint8_t> CoreHost::memoryData(unsigned id) const
{
    if (!f_get_memory_data || !f_get_memory_size)
        return {};
    const void *mem = f_get_memory_data(id);
    const size_t size = f_get_memory_size(id);
    if (!mem || size == 0)
        return {};
    const auto *p = static_cast<const uint8_t *>(mem);
    return std::vector<uint8_t>(p, p + size);
}

const uint8_t *CoreHost::memoryPointer(unsigned id, size_t *size) const
{
    *size = 0;
    if (!m_gameLoaded || !f_get_memory_data || !f_get_memory_size)
        return nullptr;
    const auto *data = static_cast<const uint8_t *>(f_get_memory_data(id));
    *size = data ? f_get_memory_size(id) : 0;
    return data;
}

const uint8_t *CoreHost::mappedMemory(size_t address, size_t *run) const
{
    *run = 0;
    for (const retro_memory_descriptor &d : m_memoryMap) {
        size_t offset = address - d.start;
        if (d.select == 0) {
            if (address < d.start || offset >= d.len)
                continue;
        } else if (((address ^ d.start) & d.select) != 0) {
            continue;
        }
        // Address lines that are not connected do not count: the bits above them move down.
        size_t open = d.disconnect;
        while (open) {
            const size_t below = (open & (~open + 1)) - 1;
            offset = (offset & below) | ((offset >> 1) & ~below);
            open = (open & (open - 1)) >> 1;
        }
        if (offset >= d.len)
            continue;
        *run = d.len - offset;
        if (d.disconnect) {
            const size_t lowest = d.disconnect & (~d.disconnect + 1);
            *run = std::min(*run, lowest - (address & (lowest - 1)));
        }
        return d.ptr ? static_cast<const uint8_t *>(d.ptr) + d.offset + offset : nullptr;
    }
    return nullptr;
}

// ---------- Disc set ----------

unsigned CoreHost::diskCount() const
{
    return f_diskGetCount ? f_diskGetCount() : 0;
}

unsigned CoreHost::diskIndex() const
{
    return f_diskGetIndex ? f_diskGetIndex() : 0;
}

std::string CoreHost::diskLabel(unsigned index) const
{
    if (f_diskGetLabel) {
        char label[256] = {};
        if (f_diskGetLabel(index, label, sizeof label) && label[0] != '\0')
            return std::string(label);
    }
    if (index < m_diskPaths.size()) {
        const std::string &path = m_diskPaths[index];
        const size_t slash = path.find_last_of("/\\");
        const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
        if (!name.empty())
            return name;
    }
    return "Disk " + std::to_string(index + 1);
}

bool CoreHost::selectDisk(unsigned index)
{
    if (!f_diskSetIndex || index >= diskCount())
        return false;

    const unsigned old = diskIndex();
    if (f_diskEject)
        f_diskEject(true);

    bool ok = f_diskSetIndex(index);
    if (!ok) {
        // The new disc could not be inserted: restore the old index before inserting it again.
        if (f_diskGetIndex && f_diskGetIndex() != old)
            f_diskSetIndex(old);
    } else {
        // The shell ejects and inserts the disc; let the core advance two frames.
        runFrame();
        runFrame();
        if (f_diskGetIndex && f_diskGetIndex() != index)
            ok = false;
    }
    if (f_diskEject)
        f_diskEject(false);
    return ok;
}

// ---------- Options ----------

CoreOption *CoreHost::findOptionLocked(const std::string &key)
{
    for (auto &o : m_coreOptions)
        if (o.key == key)
            return &o;
    return nullptr;
}

bool CoreHost::applyCoreOptionsV2(const retro_core_options_v2 &opts)
{
    std::lock_guard<std::mutex> g(m_optLock);

    // Selected values survive a new registration.
    std::map<std::string, std::string> previous;
    for (const auto &o : m_coreOptions)
        previous.emplace(o.key, o.current);

    m_coreOptionCategories.clear();
    if (opts.categories) {
        for (const retro_core_option_v2_category *c = opts.categories; c->key; ++c) {
            CoreOptionCategory cat;
            cat.key = c->key;
            cat.desc = c->desc ? c->desc : c->key;
            cat.info = c->info ? c->info : "";
            m_coreOptionCategories.push_back(std::move(cat));
        }
    }

    std::vector<CoreOption> parsed;
    if (opts.definitions) {
        for (const retro_core_option_v2_definition *d = opts.definitions; d->key; ++d) {
            CoreOption o;
            o.key = d->key;
            o.desc = d->desc ? d->desc : d->key;
            o.info = d->info ? d->info : "";
            o.category = d->category_key ? d->category_key : "";
            for (size_t i = 0; i < RETRO_NUM_CORE_OPTION_VALUES_MAX && d->values[i].value; ++i) {
                CoreOptionValue val;
                val.value = d->values[i].value;
                val.label = d->values[i].label ? d->values[i].label : d->values[i].value;
                o.values.push_back(std::move(val));
            }
            if (o.values.empty())
                continue;  // an option without values cannot be shown
            o.defaultValue = o.values.front().value;
            if (d->default_value) {
                for (const auto &val : o.values) {
                    if (val.value == d->default_value) {
                        o.defaultValue = val.value;
                        break;
                    }
                }
            }
            auto it = previous.find(o.key);
            o.current = it != previous.end() ? it->second : o.defaultValue;
            bool keep = false;
            for (const auto &val : o.values)
                if (val.value == o.current) keep = true;
            if (!keep)
                o.current = o.defaultValue;
            parsed.push_back(std::move(o));
        }
    }
    m_coreOptions = std::move(parsed);
    return true;
}

std::map<std::string, std::string> CoreHost::options() const
{
    std::lock_guard<std::mutex> g(m_optLock);
    std::map<std::string, std::string> out;
    for (const auto &o : m_coreOptions) {
        auto p = m_pending.find(o.key);
        out.emplace(o.key, p == m_pending.end() ? o.current : p->second);
    }
    return out;
}

std::vector<CoreOption> CoreHost::coreOptions() const
{
    std::lock_guard<std::mutex> g(m_optLock);
    std::vector<CoreOption> out = m_coreOptions;
    for (auto &o : out) {
        auto p = m_pending.find(o.key);
        if (p != m_pending.end())
            o.current = p->second;
    }
    return out;
}

std::vector<CoreOptionCategory> CoreHost::coreOptionCategories() const
{
    std::lock_guard<std::mutex> g(m_optLock);
    return m_coreOptionCategories;
}

std::vector<InputDescriptor> CoreHost::inputDescriptors() const
{
    std::lock_guard<std::mutex> g(m_descLock);
    return m_inputDescriptors;
}

bool CoreHost::setOption(const std::string &key, const std::string &value)
{
    std::lock_guard<std::mutex> g(m_optLock);
    CoreOption *opt = findOptionLocked(key);
    if (!opt)
        return false;
    bool valid = false;
    for (const auto &v : opt->values)
        if (v.value == value) valid = true;
    if (!valid)
        return false;
    m_pending[key] = value;
    return true;
}

// ---------- Environment requests ----------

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
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        // Pressed buttons can be queried with a single bit mask.
        if (data)
            *static_cast<bool *>(data) = true;
        return true;

    case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION:
        if (!data) return false;
        *static_cast<unsigned *>(data) = 1;
        return true;
    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE: {
        if (!data) return false;
        const auto *cb = static_cast<const retro_disk_control_callback *>(data);
        f_diskEject = cb->set_eject_state;
        f_diskEjected = cb->get_eject_state;
        f_diskGetIndex = cb->get_image_index;
        f_diskSetIndex = cb->set_image_index;
        f_diskGetCount = cb->get_num_images;
        f_diskGetLabel = nullptr;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE: {
        if (!data) return false;
        const auto *cb = static_cast<const retro_disk_control_ext_callback *>(data);
        f_diskEject = cb->set_eject_state;
        f_diskEjected = cb->get_eject_state;
        f_diskGetIndex = cb->get_image_index;
        f_diskSetIndex = cb->set_image_index;
        f_diskGetCount = cb->get_num_images;
        f_diskGetLabel = cb->get_image_label;
        return true;
    }

    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
        if (!data) return false;
        *static_cast<unsigned *>(data) = 2;
        return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
        if (!data) return false;
        return applyCoreOptionsV2(*static_cast<const retro_core_options_v2 *>(data));
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL: {
        if (!data) return false;
        const auto *intl = static_cast<const retro_core_options_v2_intl *>(data);
        if (!intl->us) return false;
        return applyCoreOptionsV2(*intl->us);
    }
    case RETRO_ENVIRONMENT_SET_VARIABLES: {
        // The "Description; value1|value2|..." form: the first value is the default.
        std::lock_guard<std::mutex> g(m_optLock);
        for (const retro_variable *v = static_cast<const retro_variable *>(data); v && v->key; ++v) {
            const std::string spec = v->value ? v->value : "";
            const size_t semi = spec.find("; ");
            const std::string desc = semi == std::string::npos ? std::string() : spec.substr(0, semi);
            const std::string list = semi == std::string::npos ? spec : spec.substr(semi + 2);

            CoreOption opt;
            opt.key = v->key;
            opt.desc = desc.empty() ? std::string(v->key) : desc;
            size_t start = 0;
            while (start < list.size()) {
                size_t bar = list.find('|', start);
                if (bar == std::string::npos)
                    bar = list.size();
                std::string item = list.substr(start, bar - start);
                if (!item.empty())
                    opt.values.push_back({item, item});
                start = bar + 1;
            }
            if (opt.values.empty())
                continue;
            opt.defaultValue = opt.values.front().value;

            CoreOption *existing = findOptionLocked(opt.key);
            if (existing) {
                opt.current = existing->current;
                bool keep = false;
                for (const auto &val : opt.values)
                    if (val.value == opt.current) keep = true;
                if (!keep)
                    opt.current = opt.defaultValue;
                *existing = std::move(opt);
            } else {
                opt.current = opt.defaultValue;
                m_coreOptions.push_back(std::move(opt));
            }
        }
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        auto *v = static_cast<retro_variable *>(data);
        if (!v || !v->key)
            return false;
        std::lock_guard<std::mutex> g(m_optLock);
        CoreOption *opt = findOptionLocked(v->key);
        if (!opt) {
            v->value = nullptr;
            return false;
        }
        v->value = opt->current.c_str();
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: {
        // Pending changes are applied only here, so that the current.c_str() pointers
        // stay valid in the emulation thread.
        if (!data) return false;
        bool changed = false;
        {
            std::lock_guard<std::mutex> g(m_optLock);
            for (const auto &p : m_pending) {
                CoreOption *opt = findOptionLocked(p.first);
                if (!opt)
                    continue;
                if (opt->current != p.second) {
                    opt->current = p.second;
                    changed = true;
                }
            }
            m_pending.clear();
        }
        *static_cast<bool *>(data) = changed;
        return true;
    }

    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: {
        if (!data) return false;
        std::vector<InputDescriptor> list;
        for (const retro_input_descriptor *d = static_cast<const retro_input_descriptor *>(data);
             d->description; ++d) {
            InputDescriptor in;
            in.port = d->port;
            in.device = d->device;
            in.index = d->index;
            in.id = d->id;
            in.description = d->description;
            list.push_back(std::move(in));
        }
        std::lock_guard<std::mutex> g(m_descLock);
        m_inputDescriptors = std::move(list);
        return true;
    }

    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS: {
        if (!data) return false;
        const auto *map = static_cast<const retro_memory_map *>(data);
        m_memoryMap.assign(map->descriptors, map->descriptors + map->num_descriptors);
        return true;
    }

    case RETRO_ENVIRONMENT_GET_FASTFORWARDING:
        if (!data) return false;
        *static_cast<bool *>(data) = m_fastForward.load();
        return true;
    case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:
        if (!data) return false;
        *static_cast<int *>(data) = 0x3;  // bit0 video, bit1 ses
        return true;

    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
        // Limits on save states: the menu fades its slot rows accordingly.
        if (!data) return false;
        m_serializationQuirks.store(*static_cast<const uint64_t *>(data));
        return true;

    case RETRO_ENVIRONMENT_SET_HW_RENDER: {
        if (!m_hwHost)
            return false;
        auto *cb = static_cast<retro_hw_render_callback *>(data);
        if (!cb || !m_hwHost->request(cb))
            return false;
        cb->get_current_framebuffer = &CoreHost::currentFbThunk;
        cb->get_proc_address = &CoreHost::procThunk;
        m_hwActive = true;
        return true;
    }
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
        if (!m_hwHost || !m_hwHost->prepared() || !data)
            return false;
        *static_cast<unsigned *>(data) = RETRO_HW_CONTEXT_OPENGLES3;
        return true;

    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
        return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY: {
        m_avInfo.geometry = *static_cast<const retro_game_geometry *>(data);
        if (m_hwActive
            && (m_avInfo.geometry.max_width > m_hwMaxW
                || m_avInfo.geometry.max_height > m_hwMaxH))
            m_hwResize.store(true);
        return true;
    }
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: {
        m_avInfo = *static_cast<const retro_system_av_info *>(data);
        if (m_hwActive
            && (m_avInfo.geometry.max_width > m_hwMaxW
                || m_avInfo.geometry.max_height > m_hwMaxH))
            m_hwResize.store(true);
        return true;
    }
    default: {
        // Unsupported request: each command number is logged only once.
        const unsigned base = cmd & ~RETRO_ENVIRONMENT_EXPERIMENTAL;
        const bool experimental = (cmd & RETRO_ENVIRONMENT_EXPERIMENTAL) != 0;
        {
            std::lock_guard<std::mutex> g(m_logLock);
            if (!m_loggedUnsupported.insert(base).second)
                return false;
        }
        std::fprintf(stderr, "konsolos-retro: unsupported environment request %u%s\n", base,
                     experimental ? " (deneysel)" : "");
        return false;
    }
    }
}

// ---------- Video ----------

static inline uint32_t from565(uint16_t p)
{
    uint32_t r = (p >> 11) & 0x1f, g = (p >> 5) & 0x3f, b = p & 0x1f;
    return (r << 19) | ((r << 14) & 0x70000) | (g << 10) | ((g << 4) & 0x300) | (b << 3)
        | (b >> 2);
}

static inline uint32_t from1555(uint16_t p)
{
    uint32_t r = (p >> 10) & 0x1f, g = (p >> 5) & 0x1f, b = p & 0x1f;
    return (r << 19) | ((r << 14) & 0x70000) | (g << 11) | ((g << 6) & 0x700) | (b << 3)
        | (b >> 2);
}

void CoreHost::video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (data == RETRO_HW_FRAME_BUFFER_VALID) {
        if (m_hwActive && m_hwHost)
            m_hwHost->videoRefresh(w, h);
        return;
    }
    if (!data)  // same frame (GET_CAN_DUPE): the one on the screen stays
        return;
    // From here on: frames drawn by CPU cores.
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
    m_video.publish();
}

// ---------- Ses ----------

void CoreHost::pushAudio(const int16_t *data, size_t frames)
{
    std::lock_guard<std::mutex> g(m_audioLock);
    const size_t cap = m_audio.size();
    for (size_t i = 0; i < frames * 2; ++i) {
        size_t next = (m_audioWrite + 1) % cap;
        if (next == m_audioRead)  // full: drop the oldest sample (should not happen while rate control is active)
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

// ---------- Saves ----------

bool CoreHost::stateSupported() const
{
    if (!m_gameLoaded || !f_serialize_size)
        return false;
    if (f_serialize_size() == 0)
        return false;
    return (serializationQuirks() & RETRO_SERIALIZATION_QUIRK_INCOMPLETE) == 0;
}

std::vector<uint8_t> CoreHost::saveState()
{
    if (!m_gameLoaded || !f_serialize_size || !f_serialize)
        return {};
    std::vector<uint8_t> buf(f_serialize_size());
    if (buf.empty() || !f_serialize(buf.data(), buf.size()))
        buf.clear();
    return buf;
}

bool CoreHost::loadState(const std::vector<uint8_t> &data)
{
    if (!m_gameLoaded || !f_unserialize)
        return false;
    return !data.empty() && f_unserialize(data.data(), data.size());
}

uint64_t CoreHost::sramDigest() const
{
    if (!f_get_memory_data || !f_get_memory_size)
        return 0;
    const void *mem = f_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    const size_t size = f_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!mem || size == 0)
        return 0;
    const auto *p = static_cast<const uint8_t *>(mem);
    uint64_t h = 14695981039346656037ULL;  // FNV-1a 64
    for (size_t i = 0; i < size; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

bool CoreHost::writeSram(const std::string &path)
{
    if (!f_get_memory_data || !f_get_memory_size)
        return true;
    const void *mem = f_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    const size_t size = f_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!mem || size == 0)
        return true;  // this game has no battery save
    std::string err;
    if (!writeFileAtomic(path, mem, size, &err)) {
        std::fprintf(stderr, "konsolos-retro: could not write the SRAM (%s): %s\n", path.c_str(), err.c_str());
        return false;
    }
    m_writtenDigest = sramDigest();
    m_writtenDigestValid = true;
    return true;
}

bool CoreHost::readSram(const std::string &path)
{
    if (!f_get_memory_data || !f_get_memory_size)
        return true;
    void *mem = f_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    const size_t size = f_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!mem || size == 0)
        return true;

    std::vector<uint8_t> data;
    if (!readFile(path, data))
        return false;

    if (data.size() != size)
        std::fprintf(stderr, "konsolos-retro: the SRAM file has %zu bytes, expected %zu bytes\n",
                     data.size(), size);

    const size_t n = std::min(size, data.size());
    std::memcpy(mem, data.data(), n);
    // Short file: leave the rest of the region untouched (some cores use 0xFF).

    // The contents in memory now count as "last written".
    m_writtenDigest = sramDigest();
    m_writtenDigestValid = true;
    return true;
}

CoreHost::SramWrite CoreHost::writeSramIfChanged(const std::string &path)
{
    if (!f_get_memory_data || !f_get_memory_size)
        return SramWrite::NoSram;
    const void *mem = f_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    const size_t size = f_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!mem || size == 0)
        return SramWrite::NoSram;

    const uint64_t digest = sramDigest();
    if (m_writtenDigestValid && digest == m_writtenDigest)
        return SramWrite::Unchanged;

    std::string err;
    if (!writeFileAtomic(path, mem, size, &err)) {
        std::fprintf(stderr, "konsolos-retro: could not write the SRAM (%s): %s\n", path.c_str(), err.c_str());
        return SramWrite::Failed;
    }
    m_writtenDigest = digest;
    m_writtenDigestValid = true;
    return SramWrite::Written;
}

// ---------- Static callbacks ----------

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
    if (!s_active || port >= kPlayers)
        return 0;
    const Player &player = s_active->m_players[port];
    if (device == RETRO_DEVICE_ANALOG) {
        if (index == RETRO_DEVICE_INDEX_ANALOG_LEFT || index == RETRO_DEVICE_INDEX_ANALOG_RIGHT) {
            const int i = index == RETRO_DEVICE_INDEX_ANALOG_LEFT ? 0 : 1;
            if (id == RETRO_DEVICE_ID_ANALOG_X)
                return player.axisX[i].load();
            if (id == RETRO_DEVICE_ID_ANALOG_Y)
                return player.axisY[i].load();
        } else if (index == RETRO_DEVICE_INDEX_ANALOG_BUTTON) {
            if (id < 16)
                return player.analogBtn[id].load();
        }
        return 0;
    }
    if (device != RETRO_DEVICE_JOYPAD)
        return 0;
    uint16_t b = player.buttons.load();
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
        return int16_t(b);
    if (id > RETRO_DEVICE_ID_JOYPAD_R3)
        return 0;
    return (b >> id) & 1;
}

uintptr_t CoreHost::currentFbThunk()
{
    if (!s_active || !s_active->m_hwHost)
        return 0;
    return s_active->m_hwHost->currentFramebuffer();
}

retro_proc_address_t CoreHost::procThunk(const char *name)
{
    if (!s_active || !s_active->m_hwHost)
        return nullptr;
    return s_active->m_hwHost->procAddress(name);
}

void CoreHost::logThunk(enum retro_log_level level, const char *fmt, ...)
{
    static const char *names[] = {"debug", "info", "warn", "error"};
    std::fprintf(stderr, "[core %s] ", names[level < 4 ? level : 3]);
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(stderr, fmt, ap);
    va_end(ap);
}

} // namespace konsolos
