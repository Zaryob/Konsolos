// Oyun oturumu: çekirdeği kendi iş parçacığında çalıştırır, menüye
// QML'den çağrılabilen işlemleri açar (devam, kaydet, yükle, hızlı ileri).
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "audio_pipeline.h"
#include "core_host.h"
#include "hw_render.h"
#include "input_mapper.h"

class QKeyEvent;
// Wayland/X11'de Qt nativeScanCode'u XKB kodu (evdev + 8); EGLFS'te 0.
// KONSOLOS_SCANCODE_OFFSET ile ezilir. Session ve AppController aynı kaydırmayı kullanır.
int konsolosScancodeOffset();

// Libretro düğme kimliğinin menü adı ("A", "UP", ...); tanınmazsa boş döner.
QString konsolosButtonName(unsigned id);

class Session : public QObject, public konsolos::InputMapper::Sink {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Session C++ tarafında oluşturulur")
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(int fastForward READ fastForward WRITE setFastForward NOTIFY fastForwardChanged)
    Q_PROPERTY(QString gameTitle READ gameTitle CONSTANT)
    Q_PROPERTY(QVariantList saveSlots READ saveSlots NOTIFY slotsChanged)
    Q_PROPERTY(bool hasAutoState READ hasAutoState NOTIFY slotsChanged)
    Q_PROPERTY(bool stateSupported READ stateSupported NOTIFY slotsChanged)
    Q_PROPERTY(int playMinutes READ playMinutes NOTIFY playMinutesChanged)
    Q_PROPERTY(int diskCount READ diskCount NOTIFY disksChanged)
    Q_PROPERTY(int diskIndex READ diskIndex NOTIFY disksChanged)
    Q_PROPERTY(bool dpadToggleAvailable READ dpadToggleAvailable NOTIFY dpadChanged)
    Q_PROPERTY(bool dpadStick READ dpadStick WRITE setDpadStick NOTIFY dpadChanged)
public:
    enum LoadResult {
        LoadOk = 0,
        LoadMissing,
        LoadVersionMismatch,
        LoadFailed
    };
    Q_ENUM(LoadResult)

    explicit Session(QObject *parent = nullptr);
    ~Session() override;

    bool start(const QString &corePath, const QString &romPath, QString *error);
    konsolos::CoreHost &host() { return m_host; }
    konsolos::AudioPipeline &audio() { return m_audio; }
    // Görünüm kendi tuttuğu kareler boyunca HwRender'ı yaşatır.
    std::shared_ptr<konsolos::HwRender> hwRender() const { return m_hwRender; }

    // Sahne grafiği penceresi (GPU çekirdekleri için paylaşılan bağlam).
    void setRenderWindow(QQuickWindow *window) { m_renderWindow = window; }
    void setSystemId(const QString &id);

    bool paused() const { return m_paused; }
    int fastForward() const { return m_fastForward; }
    void setFastForward(int f);
    QString gameTitle() const { return m_title; }
    int playMinutes() const { return m_playMinutes; }
    Q_INVOKABLE int playSeconds() const;

    int diskCount() const { return m_diskCount; }
    int diskIndex() const { return m_diskIndex; }
    Q_INVOKABLE bool selectDisk(int index);

    bool dpadToggleAvailable() const { return m_dpadAvailable; }
    bool dpadStick() const { return m_dpadStick; }
    void setDpadStick(bool stick);

    Q_INVOKABLE void pause();
    Q_INVOKABLE void resume();
    Q_INVOKABLE bool saveState(int slot);
    Q_INVOKABLE int loadState(int slot);
    Q_INVOKABLE int loadState(int slot, bool force);
    Q_INVOKABLE int resumeAutoState();
    Q_INVOKABLE int resumeAutoState(bool force);
    Q_INVOKABLE void saveAndQuit();
    Q_INVOKABLE void flushSram();
    Q_INVOKABLE bool saveScreenshot();

    QVariantList saveSlots() const;
    bool hasAutoState() const;
    bool stateSupported() const;
    QString slotBase(int slot) const;
    bool runOnEmuThread(std::function<void()> fn);

    // Pencereden gelen tuşlar; SELECT+START menüyü açar.
    bool handleKey(QKeyEvent *ev);
    bool loadInputMap(const QString &jsonPath);

    // Menü tuşları için: aynı tarama kodu kaydırmasıyla libretro düğme adı.
    Q_INVOKABLE QString buttonForKey(int nativeScanCode) const;

    // Odak gitti: basılı tuşları bırak, oyunu duraklat.
    void focusLost();

signals:
    void pausedChanged();
    void fastForwardChanged();
    void quitRequested();
    void frameReady();      // emülasyon iş parçacığından; kuyruklu bağlantıyla gelir
    void slotsChanged();
    void playMinutesChanged();
    void disksChanged();
    void dpadChanged();
    void saveFailed(QString message);
    void screenshotSaved(QString path);
    void screenshotFailed(QString message);

private:
    // konsolos::InputMapper::Sink
    void setButton(unsigned id, bool down) override;
    void setAnalog(unsigned index, unsigned id, int16_t value) override;
    void toggleMenu() override;

    void emulationMain();        // emülasyon iş parçacığı: yükle, çalıştır, kapat
    bool loadSession(QString *error);   // yükleme aşaması (emülasyon iş parçacığı)
    void runLoop();              // kare döngüsü (emülasyon iş parçacığı)
    void shutdownSession();      // kalan komutlar, SRAM, bağlam, çekirdek
    void handBackContext();      // bağlamı GUI iş parçacığına geri ver

    void processCommands();      // emülasyon iş parçacığı
    size_t drainHostAudio();     // çekirdeğin tüm sesini toplar
    void reportAudioStats();     // 5 saniyelik pencere
    void updatePlayMinutes();    // dakika değiştiyse sinyal verir
    void refreshDisks();         // emülasyon iş parçacığından disk bilgisini al
    QString saveTitle() const;   // dosya adı için başlık (boşsa "oyunsuz")
    QString sramPath() const;
    static bool isDpadId(unsigned id);

    konsolos::CoreHost m_host;
    std::shared_ptr<konsolos::HwRender> m_hwRender = std::make_shared<konsolos::HwRender>();
    konsolos::AudioPipeline m_audio{48000.0, 0.064, 0.005};
    std::vector<int16_t> m_audioScratch;
    double m_audioInRate = 48000.0;
    bool m_audioDropping = false;

    QPointer<QQuickWindow> m_renderWindow;

    std::unique_ptr<QThread> m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_pauseRequested{false};
    std::atomic<bool> m_idle{false};   // iş parçacığı duraklamada bekliyor
    std::atomic<bool> m_stateSupported{false};   // emülasyon iş parçacığı hesaplar
    bool m_paused = false;
    bool m_exitFailed = false;         // "Kaydet ve çık" ilk denemede başarısız
    std::atomic<int> m_fastForward{1};
    QString m_title, m_safeTitle, m_romPath, m_dataDir;
    QString m_systemId;
    int m_diskCount = 0;
    int m_diskIndex = 0;

    // Yükleme el sıkışması: start() yükleme bitene kadar bekler.
    QString m_pendingCore, m_pendingRom;
    std::mutex m_loadMutex;
    std::condition_variable m_loadCv;
    bool m_loadDone = false;
    bool m_loadOk = false;
    QString m_loadError;

    // Yön tuşları -> sol çubuk
    bool m_dpadAvailable = false;
    bool m_dpadStick = true;
    unsigned m_dpadDown = 0;

    std::deque<std::function<void()>> m_commands;
    std::mutex m_cmdMutex;
    bool m_acceptCommands = false;     // m_cmdMutex korur: döngü bitince komut reddedilir

    // Tuş eşleme; yalnızca arayüz iş parçacığından dokunulur.
    konsolos::InputMapper m_input{*this};
    std::unordered_set<uint32_t> m_mappedKeys;
    std::unordered_map<uint32_t, QString> m_keyButtons;   // tarama kodu -> düğme adı
    QElapsedTimer m_clock;
    QTimer m_tickTimer;                // bekleyen basış/bırakma için 10 ms

    // Oynanan süre (duraklama hariç).
    QElapsedTimer m_playClock;
    qint64 m_playAccumMs = 0;
    int m_playMinutes = 0;
    QTimer m_minuteTimer;

    // Zamanlama penceresi; yalnızca emülasyon iş parçacığı dokunur.
    uint64_t m_lateWakeups = 0;
    uint64_t m_skippedFrames = 0;
    double m_wakeMaxMs = 0.0;
};
