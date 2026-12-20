#include "session.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QSaveFile>
#include <QStandardPaths>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <thread>
#include <unordered_map>
#include <utility>

Session::Session(QObject *parent) : QObject(parent)
{
    m_dataDir = QDir::homePath() + "/.local/share/pt35/retro";
    for (const char *d : {"system", "saves", "states", "screenshots"})
        QDir().mkpath(m_dataDir + "/" + d);

    m_clock.start();
    m_tickTimer.setInterval(10);
    connect(&m_tickTimer, &QTimer::timeout, this, [this] {
        m_input.tick(m_clock.elapsed());
        if (!m_input.hasPending())
            m_tickTimer.stop();
    });
}

Session::~Session()
{
    m_running = false;
    if (m_thread)
        m_thread->wait();
    m_host.writeSram(sramPath().toStdString());
}

bool Session::start(const QString &corePath, const QString &romPath, QString *error)
{
    std::string err;
    m_host.setDirectories((m_dataDir + "/system").toStdString(),
                          (m_dataDir + "/saves").toStdString());
    if (!m_host.loadCore(corePath.toStdString(), &err)
        || !m_host.loadGame(romPath.toStdString(), &err)) {
        if (error) *error = QString::fromStdString(err);
        return false;
    }
    m_romPath = romPath;
    m_title = romPath.isEmpty() ? QString::fromUtf8(m_host.systemInfo().library_name)
                                : QFileInfo(romPath).completeBaseName();
    m_host.readSram(sramPath().toStdString());

    const double inRate = m_host.avInfo().timing.sample_rate;
    m_audioInRate = inRate > 0 ? inRate : 48000.0;
    m_audio.setInputRate(m_audioInRate);

    // Not: çekirdek yüklendiği iş parçacığından farklı bir iş parçacığında
    // çalıştırılıyor. Yazılım çekirdekleri için sorun değil; GPU çekirdekleri
    // (SET_HW_RENDER) için yükleme de emülasyon iş parçacığına taşınmalı.
    m_running = true;
    m_thread.reset(QThread::create([this] { loop(); }));
    m_thread->setObjectName("pt35-emu");
    m_thread->start(QThread::HighPriority);
    return true;
}

size_t Session::drainHostAudio()
{
    constexpr size_t kChunk = 2048;
    size_t frames = 0;
    for (;;) {
        const size_t need = (frames + kChunk) * 2;  // int16 sayısı
        if (m_audioScratch.size() < need)
            m_audioScratch.resize(need);
        const size_t got = m_host.drainAudio(m_audioScratch.data() + frames * 2, kChunk);
        frames += got;
        if (got < kChunk)
            break;
    }
    return frames;
}

void Session::reportAudioStats()
{
    const pt35::AudioStats s = m_audio.takeStats();
    const bool forced = qEnvironmentVariableIntValue("PT35_AUDIO_LOG") == 1;
    const bool wrong = s.underrunEvents != 0 || s.underrunFrames != 0
                    || s.overrunFrames != 0 || m_skippedFrames != 0;
    if (!forced && !wrong)
        return;
    std::fprintf(stderr,
                 "ses: doluluk ort %.2f (%.2f-%.2f), oran %.5f-%.5f, "
                 "eksik %llu olay (%llu kare), taşma %llu kare\n",
                 s.fillAvg, s.fillMin, s.fillMax, s.ratioMin, s.ratioMax,
                 static_cast<unsigned long long>(s.underrunEvents),
                 static_cast<unsigned long long>(s.underrunFrames),
                 static_cast<unsigned long long>(s.overrunFrames));
    std::fprintf(stderr,
                 "zamanlama: geç uyanma %llu, en çok gecikme %.1f ms, atlanan %llu kare\n",
                 static_cast<unsigned long long>(m_lateWakeups), m_wakeMaxMs,
                 static_cast<unsigned long long>(m_skippedFrames));
    m_lateWakeups = 0;
    m_skippedFrames = 0;
    m_wakeMaxMs = 0.0;
}

void Session::loop()
{
    using clock = std::chrono::steady_clock;
    const double fps = m_host.avInfo().timing.fps > 0 ? m_host.avInfo().timing.fps : 60.0;
    const auto frame = std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(1.0 / fps));
    auto next = clock::now();
    QElapsedTimer sramTimer, statTimer;
    sramTimer.start();
    statTimer.start();

    while (m_running) {
        if (m_pauseRequested) {
            m_idle = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            next = clock::now();
            continue;
        }
        m_idle = false;
        for (int i = 0; i < m_fastForward; ++i)
            m_host.runFrame();
        emit frameReady();

        const size_t frames = drainHostAudio();

        const double inRate = m_host.avInfo().timing.sample_rate;
        if (inRate > 0 && inRate != m_audioInRate) {
            m_audioInRate = inRate;
            m_audio.setInputRate(inRate);
        }

        if (m_fastForward > 1) {
            if (!m_audioDropping) {
                m_audioDropping = true;
                m_host.setFastForward(true);
            }
            m_audio.setMuted(true);  // hızlı ileri: örnekleri at
        } else {
            if (m_audioDropping) {
                m_audioDropping = false;
                m_host.setFastForward(false);
                m_audio.flush();       // bayat örnekleri atmadan sesi açma
                m_audio.setMuted(false);
            }
            m_audio.pushFrame(m_audioScratch.data(), frames);
        }

        // Sabit saatle zamanlama; ses, dinamik oran kontrolüyle bu saate uyuyor.
        if (sramTimer.elapsed() > 30000) {
            m_host.writeSram(sramPath().toStdString());
            sramTimer.restart();
        }
        if (statTimer.elapsed() > 5000) {
            reportAudioStats();
            statTimer.restart();
        }
        next += frame;
        std::this_thread::sleep_until(next);

        // Geç uyanma ölçümü: uzun gecikmede birikmiş kareleri kovalamayız.
        const auto now = clock::now();
        auto late = now - next;
        if (late < clock::duration::zero())
            late = clock::duration::zero();
        const double lateMs = std::chrono::duration<double, std::milli>(late).count();
        if (lateMs > m_wakeMaxMs)
            m_wakeMaxMs = lateMs;
        if (late > frame)
            ++m_lateWakeups;
        if (late > 3 * frame) {
            m_skippedFrames += static_cast<uint64_t>(late / frame);
            next = now;
        }
    }
}

void Session::pause()
{
    if (m_paused) return;
    m_input.setMenuOpen(true);   // oyuna giden tuşları bırak
    m_pauseRequested = true;
    while (!m_idle && m_running)  // iş parçacığının kare ortasında olmadığından emin ol
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    m_audio.flush();
    m_audio.setMuted(true);
    m_paused = true;
    emit pausedChanged();
}

void Session::resume()
{
    if (!m_paused) return;
    m_paused = false;
    m_input.setMenuOpen(false);
    m_audio.setMuted(false);
    m_pauseRequested = false;
    emit pausedChanged();
}

void Session::focusLost()
{
    m_input.releaseAll();
    if (!m_paused)
        pause();
}

void Session::setButton(unsigned id, bool down)
{
    m_host.setButton(id, down);
}

void Session::toggleMenu()
{
    m_paused ? resume() : pause();
}

void Session::setFastForward(int f)
{
    f = qBound(1, f, 4);
    if (f == m_fastForward) return;
    m_fastForward = f;
    emit fastForwardChanged();
}

QString Session::sramPath() const
{
    return m_dataDir + "/saves/" + m_title + ".srm";
}

QString Session::statePath(int slot) const
{
    QDir().mkpath(m_dataDir + "/states/" + m_title);
    return m_dataDir + "/states/" + m_title + "/slot" + QString::number(slot) + ".state";
}

bool Session::saveState(int slot)
{
    bool wasPaused = m_paused;
    pause();
    std::vector<uint8_t> data = m_host.saveState();
    bool ok = false;
    if (!data.empty()) {
        // QSaveFile: geçici dosyaya yazar, commit() ile yerine taşır (atomik).
        QSaveFile out(statePath(slot));
        if (out.open(QIODevice::WriteOnly)) {
            out.write(reinterpret_cast<const char *>(data.data()), qint64(data.size()));
            ok = out.commit();
        }
        // TODO: son kareden 160x120 PNG küçük resim + slotN.json (zaman, çekirdek sürümü)
    }
    if (!wasPaused) resume();
    return ok;
}

bool Session::loadState(int slot)
{
    QFile f(statePath(slot));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QByteArray bytes = f.readAll();
    bool wasPaused = m_paused;
    pause();
    std::vector<uint8_t> data(bytes.begin(), bytes.end());
    bool ok = m_host.loadState(data);
    if (!wasPaused) resume();
    return ok;
}

void Session::saveAndQuit()
{
    pause();
    saveState(0);  // 0 = otomatik yuva
    m_host.writeSram(sramPath().toStdString());
    emit quitRequested();
}

bool Session::loadInputMap(const QString &jsonPath)
{
    QFile f(jsonPath);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject keys = QJsonDocument::fromJson(f.readAll()).object().value("keys").toObject();

    std::unordered_map<uint32_t, unsigned> map;
    m_mappedKeys.clear();
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        const std::string name = it.key().toStdString();
        const std::string button = it.value().toString().toStdString();
        uint32_t code = 0;
        unsigned id = 0;
        if (!pt35::evdevCodeFromName(name, &code)
            || !pt35::retroButtonFromName(button, &id)) {
            std::fprintf(stderr, "pt35-retro: input.json: bilinmeyen tuş \"%s\"\n",
                         !pt35::evdevCodeFromName(name, &code) ? name.c_str() : button.c_str());
            continue;
        }
        map[code] = id;
        m_mappedKeys.insert(code);
    }
    m_input.setMap(std::move(map));
    return !m_mappedKeys.empty();
}

bool Session::handleKey(QKeyEvent *ev)
{
    // Wayland ve X11'de Qt'nin nativeScanCode'u XKB kodu (evdev + 8).
    // EGLFS'te giriş eklentisine göre değişebilir: cihazda evtest ile karşılaştırılmalı,
    // gerekirse PT35_SCANCODE_OFFSET ile ezilir.
    static const int offset = qEnvironmentVariableIsSet("PT35_SCANCODE_OFFSET")
        ? qEnvironmentVariableIntValue("PT35_SCANCODE_OFFSET")
        : (QGuiApplication::platformName() == QLatin1String("wayland")
           || QGuiApplication::platformName() == QLatin1String("xcb")) ? 8 : 0;
    const quint32 code = quint32(ev->nativeScanCode()) - quint32(offset);
    const bool down = ev->type() == QEvent::KeyPress;

    if (ev->isAutoRepeat())
        return m_mappedKeys.count(code) != 0;

    const bool consumed = m_input.keyEvent(code, down, m_clock.elapsed());
    if (m_input.hasPending() && !m_tickTimer.isActive())
        m_tickTimer.start();
    return consumed;
}
