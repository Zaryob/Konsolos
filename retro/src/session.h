// Oyun oturumu: çekirdeği kendi iş parçacığında çalıştırır, menüye
// QML'den çağrılabilen işlemleri açar (devam, kaydet, yükle, hızlı ileri).
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <unordered_set>
#include <vector>

#include "audio_pipeline.h"
#include "core_host.h"
#include "input_mapper.h"

class QKeyEvent;

class Session : public QObject, public pt35::InputMapper::Sink {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Session C++ tarafında oluşturulur")
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(int fastForward READ fastForward WRITE setFastForward NOTIFY fastForwardChanged)
    Q_PROPERTY(QString gameTitle READ gameTitle CONSTANT)
public:
    explicit Session(QObject *parent = nullptr);
    ~Session() override;

    bool start(const QString &corePath, const QString &romPath, QString *error);
    pt35::CoreHost &host() { return m_host; }
    pt35::AudioPipeline &audio() { return m_audio; }

    bool paused() const { return m_paused; }
    int fastForward() const { return m_fastForward; }
    void setFastForward(int f);
    QString gameTitle() const { return m_title; }

    Q_INVOKABLE void pause();
    Q_INVOKABLE void resume();
    Q_INVOKABLE bool saveState(int slot);
    Q_INVOKABLE bool loadState(int slot);
    Q_INVOKABLE void saveAndQuit();

    // Pencereden gelen tuşlar; SELECT+START menüyü açar.
    bool handleKey(QKeyEvent *ev);
    bool loadInputMap(const QString &jsonPath);

    // Odak gitti: basılı tuşları bırak, oyunu duraklat.
    void focusLost();

signals:
    void pausedChanged();
    void fastForwardChanged();
    void quitRequested();
    void frameReady();      // emülasyon iş parçacığından; kuyruklu bağlantıyla gelir

private:
    // pt35::InputMapper::Sink
    void setButton(unsigned id, bool down) override;
    void toggleMenu() override;

    void loop();                 // emülasyon iş parçacığı
    size_t drainHostAudio();     // çekirdeğin tüm sesini toplar
    void reportAudioStats();     // 5 saniyelik pencere
    QString sramPath() const;
    QString statePath(int slot) const;

    pt35::CoreHost m_host;
    pt35::AudioPipeline m_audio{48000.0, 0.064, 0.005};
    std::vector<int16_t> m_audioScratch;
    double m_audioInRate = 48000.0;
    bool m_audioDropping = false;

    std::unique_ptr<QThread> m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_pauseRequested{false};
    std::atomic<bool> m_idle{false};   // iş parçacığı duraklamada bekliyor
    bool m_paused = false;
    std::atomic<int> m_fastForward{1};
    QString m_title, m_romPath, m_dataDir;

    // Tuş eşleme; yalnızca arayüz iş parçacığından dokunulur.
    pt35::InputMapper m_input{*this};
    std::unordered_set<uint32_t> m_mappedKeys;
    QElapsedTimer m_clock;
    QTimer m_tickTimer;                // bekleyen basış/bırakma için 10 ms

    // Zamanlama penceresi; yalnızca emülasyon iş parçacığı dokunur.
    uint64_t m_lateWakeups = 0;
    uint64_t m_skippedFrames = 0;
    double m_wakeMaxMs = 0.0;
};
