// konsolos-retro: libretro core host (does not depend on Qt).
// Opens one core with dlopen, makes the retro_* calls and writes the picture to the
// frame queue and the sound to the ring buffer.
#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "libretro.h"

namespace konsolos {

struct VideoFrame {
    std::vector<uint32_t> pixels;  // always converted to XRGB8888
    unsigned width = 0;
    unsigned height = 0;
    uint64_t serial = 0;           // frame number
    std::chrono::steady_clock::time_point time{};  // time of publishing
};

// A GPU frame: its texture and target slot.
struct GpuFrame {
    int slot = -1;
    unsigned texture = 0;
    unsigned width = 0;
    unsigned height = 0;
    unsigned maxWidth = 0;
    unsigned maxHeight = 0;
    uint32_t generation = 0;       // grows when the target is created again
    bool bottomLeftOrigin = false;
    uint64_t serial = 0;
    std::chrono::steady_clock::time_point time{};
    void *fence = nullptr;         // owned by HwRender while queued, by the view once taken
};

// Support for GPU cores; an interface without Qt (implemented by HwRender).
class HwRenderHost {
public:
    virtual ~HwRenderHost() = default;
    virtual bool prepared() const = 0;
    virtual bool request(retro_hw_render_callback *cb) = 0;
    virtual uintptr_t currentFramebuffer() const = 0;
    virtual retro_proc_address_t procAddress(const char *name) = 0;
    virtual bool active() const = 0;
    virtual void videoRefresh(unsigned w, unsigned h) = 0;
    virtual bool createTargets(unsigned maxW, unsigned maxH) = 0;
    virtual void destroyTargets() = 0;
    virtual void contextReset() = 0;
    virtual void contextDestroy() = 0;
    virtual void deactivate() = 0;   // the core has closed: no more frames
    virtual std::vector<GpuFrame> takeFrames() = 0;
    virtual void addViewRef(int slot, uint32_t generation) = 0;
    virtual void releaseViewRef(int slot, uint32_t generation) = 0;
    virtual void releaseFence(void *fence) = 0;   // a fence that could not be deleted is given back
    virtual bool readFrame(unsigned &w, unsigned &h, std::vector<uint32_t> &pixels) = 0;
    virtual void makeCurrent() = 0;
    virtual void detachThread() = 0;
};

// Writer: the emulation thread. Reader: the render thread.
// Every frame enters the queue; the render side takes what has piled up in one go.
class TripleBuffer {
public:
    static constexpr std::size_t kQueueSize = 4;

    VideoFrame &backBuffer() { return m_back; }
    void publish();                       // appends the back buffer to the queue
    bool takeLatest(VideoFrame &out);     // false if there is no new frame
    bool copyLatest(VideoFrame &out) const;
    std::vector<VideoFrame> takeFrames(); // all queued frames (at most 4)
private:
    VideoFrame m_back;
    VideoFrame m_last;
    std::deque<VideoFrame> m_queue;
    bool m_published = false;
    mutable std::mutex m_lock;
};

// Core options: the order of registration is kept.
struct CoreOptionValue {
    std::string value;
    std::string label;   // the value itself if the core gives no label
};

struct CoreOption {
    std::string key, desc, info, category;   // empty without a category
    std::vector<CoreOptionValue> values;
    std::string defaultValue;
    std::string current;
};

struct CoreOptionCategory {
    std::string key, desc, info;
};

// Button names shown on the settings screen.
struct InputDescriptor {
    unsigned port = 0, device = 0, index = 0, id = 0;
    std::string description;
};

class CoreHost {
public:
    enum class SramWrite { NoSram, Unchanged, Written, Failed };

    CoreHost();
    ~CoreHost();

    bool loadCore(const std::string &soPath, std::string *error);
    bool loadGame(const std::string &romPath, std::string *error); // empty path = no game
    void runFrame();
    void unload();

    // Folders (GET_SYSTEM_DIRECTORY / GET_SAVE_DIRECTORY)
    void setDirectories(const std::string &system, const std::string &saves);

    static constexpr unsigned kPlayers = 2;
    // Input: whether a libretro joypad button id is pressed
    void setButton(unsigned id, bool pressed, unsigned player = 0);
    // Analogue axis or button: index ANALOG_LEFT/RIGHT/BUTTON, id ANALOG_X/Y or a button id
    void setAnalog(unsigned index, unsigned id, int16_t value, unsigned player = 0);
    // Lets go of everything the player holds.
    void releasePlayer(unsigned player);

    // Saves
    std::vector<uint8_t> saveState();
    bool loadState(const std::vector<uint8_t> &data);
    bool writeSram(const std::string &path);      // atomic write
    bool readSram(const std::string &path);
    uint64_t sramDigest() const;                  // SAVE_RAM FNV-1a; 0 without SRAM
    SramWrite writeSramIfChanged(const std::string &path);
    uint64_t serializationQuirks() const { return m_serializationQuirks.load(); }
    bool stateSupported() const;

    const retro_system_info &systemInfo() const { return m_sysInfo; }
    const retro_system_av_info &avInfo() const { return m_avInfo; }
    TripleBuffer &video() { return m_video; }

    // A copy of a memory region (for tests and debugging).
    std::vector<uint8_t> memoryData(unsigned id) const;

    // The memory itself, for as long as the game is loaded; emulation thread.
    const uint8_t *memoryPointer(unsigned id, size_t *size) const;
    // Some cores describe the address space of the console. mappedMemory gives the byte at an
    // address of it and how many follow it without a gap; null if nothing is there.
    bool hasMemoryMap() const { return !m_memoryMap.empty(); }
    const uint8_t *mappedMemory(size_t address, size_t *run) const;

    // GPU core
    void setHwHost(HwRenderHost *host) { m_hwHost = host; }
    HwRenderHost *hwHost() { return m_hwHost; }
    bool hwActive() const { return m_hwActive; }
    bool beginHardware();   // at the start of the emulation thread; false if the targets cannot be created
    void endHardware();     // at the end of the emulation thread
    bool grabFrame(VideoFrame &out);  // a CPU frame or a read-back from the GPU

    // Disc set; called only from the emulation thread.
    unsigned diskCount() const;
    unsigned diskIndex() const;
    std::string diskLabel(unsigned index) const;
    bool selectDisk(unsigned index);

    // Sound: 16-bit stereo samples at the core's own rate.
    size_t drainAudio(int16_t *out, size_t maxFrames);

    // Core options
    std::map<std::string, std::string> options() const;          // key -> current value
    bool setOption(const std::string &key, const std::string &value);
    std::vector<CoreOption> coreOptions() const;
    std::vector<CoreOptionCategory> coreOptionCategories() const;
    std::vector<InputDescriptor> inputDescriptors() const;

    // Cheat codes, all at once; emulation thread. Not every core does something with them.
    void setCheats(const std::vector<std::string> &codes);

    // Fast forward
    void setFastForward(bool on) { m_fastForward.store(on); }
    bool fastForward() const { return m_fastForward.load(); }

private:
    // libretro callbacks have to be static; they are routed to the active instance.
    static bool envThunk(unsigned cmd, void *data);
    static void videoThunk(const void *data, unsigned w, unsigned h, size_t pitch);
    static void audioSampleThunk(int16_t l, int16_t r);
    static size_t audioBatchThunk(const int16_t *data, size_t frames);
    static void inputPollThunk();
    static int16_t inputStateThunk(unsigned port, unsigned device, unsigned index, unsigned id);
    static void logThunk(enum retro_log_level level, const char *fmt, ...);
    static uintptr_t currentFbThunk();
    static retro_proc_address_t procThunk(const char *name);

    bool environment(unsigned cmd, void *data);
    bool applyCoreOptionsV2(const retro_core_options_v2 &opts);
    CoreOption *findOptionLocked(const std::string &key);
    void video(const void *data, unsigned w, unsigned h, size_t pitch);
    void pushAudio(const int16_t *data, size_t frames);

    template <typename T> bool sym(T &fn, const char *name);

    void *m_lib = nullptr;
    retro_system_info m_sysInfo{};
    retro_system_av_info m_avInfo{};
    retro_pixel_format m_pixelFormat = RETRO_PIXEL_FORMAT_0RGB1555;
    std::string m_systemDir, m_saveDir;
    std::vector<retro_memory_descriptor> m_memoryMap;
    std::vector<uint8_t> m_romData;   // for cores with need_fullpath=false
    bool m_gameLoaded = false;

    TripleBuffer m_video;
    struct Player {
        std::atomic<uint16_t> buttons{0};
        std::atomic<int16_t> axisX[2]{};
        std::atomic<int16_t> axisY[2]{};
        std::atomic<int16_t> analogBtn[16]{};
    };
    Player m_players[kPlayers];
    std::atomic<bool> m_fastForward{false};

    std::vector<int16_t> m_audio;     // simple ring buffer, guarded by a lock
    size_t m_audioRead = 0, m_audioWrite = 0;
    std::mutex m_audioLock;

    // Options: written by the emulation thread, read by the interface.
    mutable std::mutex m_optLock;
    std::vector<CoreOption> m_coreOptions;
    std::vector<CoreOptionCategory> m_coreOptionCategories;
    std::map<std::string, std::string> m_pending;   // applied by GET_VARIABLE_UPDATE

    mutable std::mutex m_descLock;
    std::vector<InputDescriptor> m_inputDescriptors;

    mutable std::mutex m_logLock;
    std::set<unsigned> m_loggedUnsupported;
    bool m_gpuWarned = false;

    // GPU core
    HwRenderHost *m_hwHost = nullptr;
    std::atomic<bool> m_hwActive{false};   // the render thread reads it too
    std::atomic<bool> m_hwResize{false};
    unsigned m_hwMaxW = 0, m_hwMaxH = 0;

    // Disc control callbacks (copied from the core)
    retro_set_eject_state_t f_diskEject = nullptr;
    retro_get_eject_state_t f_diskEjected = nullptr;
    retro_get_image_index_t f_diskGetIndex = nullptr;
    retro_set_image_index_t f_diskSetIndex = nullptr;
    retro_get_num_images_t f_diskGetCount = nullptr;
    retro_get_image_label_t f_diskGetLabel = nullptr;
    std::vector<std::string> m_diskPaths;   // paths in the order they were added

    // Save states
    std::atomic<uint64_t> m_serializationQuirks{0};
    uint64_t m_writtenDigest = 0;
    bool m_writtenDigestValid = false;

    // Core functions
    void (*f_init)() = nullptr;
    void (*f_deinit)() = nullptr;
    unsigned (*f_api_version)() = nullptr;
    void (*f_get_system_info)(retro_system_info *) = nullptr;
    void (*f_get_system_av_info)(retro_system_av_info *) = nullptr;
    void (*f_set_environment)(retro_environment_t) = nullptr;
    void (*f_set_video_refresh)(retro_video_refresh_t) = nullptr;
    void (*f_set_audio_sample)(retro_audio_sample_t) = nullptr;
    void (*f_set_audio_sample_batch)(retro_audio_sample_batch_t) = nullptr;
    void (*f_set_input_poll)(retro_input_poll_t) = nullptr;
    void (*f_set_input_state)(retro_input_state_t) = nullptr;
    void (*f_run)() = nullptr;
    bool (*f_load_game)(const retro_game_info *) = nullptr;
    void (*f_set_controller)(unsigned, unsigned) = nullptr;   // may be missing
    void (*f_cheat_reset)() = nullptr;                        // may be missing
    void (*f_cheat_set)(unsigned, bool, const char *) = nullptr;
    void (*f_unload_game)() = nullptr;
    size_t (*f_serialize_size)() = nullptr;
    bool (*f_serialize)(void *, size_t) = nullptr;
    bool (*f_unserialize)(const void *, size_t) = nullptr;
    void *(*f_get_memory_data)(unsigned) = nullptr;
    size_t (*f_get_memory_size)(unsigned) = nullptr;

    static CoreHost *s_active;  // one core per process
};

} // namespace konsolos
