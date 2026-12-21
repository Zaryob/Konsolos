// konsolos-retro: libretro çekirdek barındırıcı (Qt'ye bağımlı değil).
// Tek bir çekirdeği dlopen ile açar, retro_* çağrılarını yapar,
// görüntüyü kare kuyruğuna, sesi halka tampona yazar.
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
    std::vector<uint32_t> pixels;  // her zaman XRGB8888'e çevrilmiş
    unsigned width = 0;
    unsigned height = 0;
    uint64_t serial = 0;           // kare numarası
    std::chrono::steady_clock::time_point time{};  // yayın anı
};

// GPU karesi: doku ve hedef yuva bilgisi.
struct GpuFrame {
    int slot = -1;
    unsigned texture = 0;
    unsigned width = 0;
    unsigned height = 0;
    unsigned maxWidth = 0;
    unsigned maxHeight = 0;
    uint32_t generation = 0;       // hedef yeniden kurulunca artar
    bool bottomLeftOrigin = false;
    uint64_t serial = 0;
    std::chrono::steady_clock::time_point time{};
    void *fence = nullptr;         // sahibi: kuyrukta HwRender, alındıktan sonra görünüm
};

// GPU çekirdeği desteği; Qt'ye bağımlı olmayan arayüz (HwRender uygular).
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
    virtual void deactivate() = 0;   // çekirdek kapandı: yeni kare yok
    virtual std::vector<GpuFrame> takeFrames() = 0;
    virtual void addViewRef(int slot, uint32_t generation) = 0;
    virtual void releaseViewRef(int slot, uint32_t generation) = 0;
    virtual void releaseFence(void *fence) = 0;   // silinemeyen fence geri verilir
    virtual bool readFrame(unsigned &w, unsigned &h, std::vector<uint32_t> &pixels) = 0;
    virtual void makeCurrent() = 0;
    virtual void detachThread() = 0;
};

// Yazan: emülasyon iş parçacığı. Okuyan: çizim iş parçacığı.
// Her kare kuyruğa girer; çizim tarafı birikenleri topluca alır.
class TripleBuffer {
public:
    static constexpr std::size_t kQueueSize = 4;

    VideoFrame &backBuffer() { return m_back; }
    void publish();                       // arka tamponu kuyruğa ekler
    bool takeLatest(VideoFrame &out);     // yeni kare yoksa false
    bool copyLatest(VideoFrame &out) const;
    std::vector<VideoFrame> takeFrames(); // biriken tüm kareler (en fazla 4)
private:
    VideoFrame m_back;
    VideoFrame m_last;
    std::deque<VideoFrame> m_queue;
    bool m_published = false;
    mutable std::mutex m_lock;
};

// Çekirdek ayarları: kayıt sırası korunur.
struct CoreOptionValue {
    std::string value;
    std::string label;   // çekirdek etiket vermezse değerin kendisi
};

struct CoreOption {
    std::string key, desc, info, category;   // kategori yoksa boş
    std::vector<CoreOptionValue> values;
    std::string defaultValue;
    std::string current;
};

struct CoreOptionCategory {
    std::string key, desc, info;
};

// Ayar ekranında gösterilen tuş adları.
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
    bool loadGame(const std::string &romPath, std::string *error); // boş yol = oyunsuz
    void runFrame();
    void unload();

    // Dizinler (GET_SYSTEM_DIRECTORY / GET_SAVE_DIRECTORY)
    void setDirectories(const std::string &system, const std::string &saves);

    // Giriş: libretro joypad tuş kimliğine göre basılı mı
    void setButton(unsigned id, bool pressed);
    // Analog eksen/düğme: index ANALOG_LEFT/RIGHT/BUTTON, id ANALOG_X/Y ya da tuş kimliği
    void setAnalog(unsigned index, unsigned id, int16_t value);

    // Kayıtlar
    std::vector<uint8_t> saveState();
    bool loadState(const std::vector<uint8_t> &data);
    bool writeSram(const std::string &path);      // atomik yazım
    bool readSram(const std::string &path);
    uint64_t sramDigest() const;                  // SAVE_RAM FNV-1a; SRAM yoksa 0
    SramWrite writeSramIfChanged(const std::string &path);
    uint64_t serializationQuirks() const { return m_serializationQuirks.load(); }
    bool stateSupported() const;

    const retro_system_info &systemInfo() const { return m_sysInfo; }
    const retro_system_av_info &avInfo() const { return m_avInfo; }
    TripleBuffer &video() { return m_video; }

    // Bellek bölgesinin kopyası (testler ve hata ayıklama için).
    std::vector<uint8_t> memoryData(unsigned id) const;

    // GPU çekirdeği
    void setHwHost(HwRenderHost *host) { m_hwHost = host; }
    HwRenderHost *hwHost() { return m_hwHost; }
    bool hwActive() const { return m_hwActive; }
    bool beginHardware();   // emülasyon iş parçacığı başında; hedefler kurulamazsa false
    void endHardware();     // emülasyon iş parçacığı sonunda
    bool grabFrame(VideoFrame &out);  // yazılım karesi ya da GPU okuması

    // Disk takımı; yalnızca emülasyon iş parçacığından çağrılır.
    unsigned diskCount() const;
    unsigned diskIndex() const;
    std::string diskLabel(unsigned index) const;
    bool selectDisk(unsigned index);

    // Ses: çekirdeğin kendi hızında 16 bit stereo örnekler.
    size_t drainAudio(int16_t *out, size_t maxFrames);

    // Çekirdek ayarları
    std::map<std::string, std::string> options() const;          // anahtar -> geçerli değer
    bool setOption(const std::string &key, const std::string &value);
    std::vector<CoreOption> coreOptions() const;
    std::vector<CoreOptionCategory> coreOptionCategories() const;
    std::vector<InputDescriptor> inputDescriptors() const;

    // İleri sarma
    void setFastForward(bool on) { m_fastForward.store(on); }
    bool fastForward() const { return m_fastForward.load(); }

private:
    // libretro geri çağrıları statik olmak zorunda; etkin örneğe yönlendirilir.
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
    std::vector<uint8_t> m_romData;   // need_fullpath=false çekirdekler için
    bool m_gameLoaded = false;

    TripleBuffer m_video;
    std::atomic<uint16_t> m_buttons{0};
    std::atomic<int16_t> m_axisX[2]{};
    std::atomic<int16_t> m_axisY[2]{};
    std::atomic<int16_t> m_analogBtn[16]{};
    std::atomic<bool> m_fastForward{false};

    std::vector<int16_t> m_audio;     // basit halka tampon (MVP: kilitli)
    size_t m_audioRead = 0, m_audioWrite = 0;
    std::mutex m_audioLock;

    // Ayarlar: emülasyon iş parçacığı yazar, arayüz okur.
    mutable std::mutex m_optLock;
    std::vector<CoreOption> m_coreOptions;
    std::vector<CoreOptionCategory> m_coreOptionCategories;
    std::map<std::string, std::string> m_pending;   // GET_VARIABLE_UPDATE uygular

    mutable std::mutex m_descLock;
    std::vector<InputDescriptor> m_inputDescriptors;

    mutable std::mutex m_logLock;
    std::set<unsigned> m_loggedUnsupported;
    bool m_gpuWarned = false;

    // GPU çekirdeği
    HwRenderHost *m_hwHost = nullptr;
    std::atomic<bool> m_hwActive{false};   // çizim iş parçacığı da okur
    std::atomic<bool> m_hwResize{false};
    unsigned m_hwMaxW = 0, m_hwMaxH = 0;

    // Disk denetimi geri çağrıları (çekirdekten kopyalanır)
    retro_set_eject_state_t f_diskEject = nullptr;
    retro_get_eject_state_t f_diskEjected = nullptr;
    retro_get_image_index_t f_diskGetIndex = nullptr;
    retro_set_image_index_t f_diskSetIndex = nullptr;
    retro_get_num_images_t f_diskGetCount = nullptr;
    retro_get_image_label_t f_diskGetLabel = nullptr;
    std::vector<std::string> m_diskPaths;   // ekleme sırasına göre yollar

    // Kayıt durumu
    std::atomic<uint64_t> m_serializationQuirks{0};
    uint64_t m_writtenDigest = 0;
    bool m_writtenDigestValid = false;

    // Çekirdek işlevleri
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
    void (*f_unload_game)() = nullptr;
    size_t (*f_serialize_size)() = nullptr;
    bool (*f_serialize)(void *, size_t) = nullptr;
    bool (*f_unserialize)(const void *, size_t) = nullptr;
    void *(*f_get_memory_data)(unsigned) = nullptr;
    size_t (*f_get_memory_size)(unsigned) = nullptr;

    static CoreHost *s_active;  // süreç başına tek çekirdek
};

} // namespace konsolos
