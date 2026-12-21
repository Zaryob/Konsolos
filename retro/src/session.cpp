#include "session.h"
#include "atomic_file.h"
#include "paths.h"
#include "savepaths.h"

#include <QBuffer>
#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <chrono>
#include <cstdio>
#include <future>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

namespace {

bool writeAtomic(const QString &path, const void *data, size_t size, std::string *error)
{
    return konsolos::writeFileAtomic(path.toStdString(), data, size, error);
}

bool writeAtomic(const QString &path, const QByteArray &data, std::string *error)
{
    return konsolos::writeFileAtomic(path.toStdString(), data.constData(), size_t(data.size()), error);
}

QJsonObject readJson(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    return doc.isObject() ? doc.object() : QJsonObject();
}

QString coreName(const konsolos::CoreHost &host)
{
    const retro_system_info &info = host.systemInfo();
    return QString::fromUtf8(info.library_name ? info.library_name : "");
}

QString coreVersion(const konsolos::CoreHost &host)
{
    const retro_system_info &info = host.systemInfo();
    return QString::fromUtf8(info.library_version ? info.library_version : "");
}

QString settingsPath()
{
    const QByteArray dir = qgetenv("KONSOLOS_CONFIG_DIR");
    if (!dir.isEmpty())
        return QString::fromLocal8Bit(dir) + QStringLiteral("/konsolos.conf");
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/konsolos/konsolos.conf");
}

} // namespace

int konsolosScancodeOffset()
{
    static const int offset = qEnvironmentVariableIsSet("KONSOLOS_SCANCODE_OFFSET")
        ? qEnvironmentVariableIntValue("KONSOLOS_SCANCODE_OFFSET")
        : (QGuiApplication::platformName() == QLatin1String("wayland")
           || QGuiApplication::platformName() == QLatin1String("xcb")) ? 8 : 0;
    return offset;
}

QString konsolosButtonName(unsigned id)
{
    static const char *const names[] = {
        "A", "B", "X", "Y", "L", "R", "START", "SELECT", "UP", "DOWN", "LEFT", "RIGHT"
    };
    for (const char *name : names) {
        unsigned mapped = 0;
        if (konsolos::retroButtonFromName(name, &mapped) && mapped == id)
            return QString::fromLatin1(name);
    }
    return {};
}

Session::Session(QObject *parent) : QObject(parent)
{
    m_dataDir = konsolosDataDir();
    for (const char *d : {"system", "saves", "states", "screenshots"})
        QDir().mkpath(m_dataDir + "/" + d);

    m_clock.start();
    m_tickTimer.setInterval(10);
    connect(&m_tickTimer, &QTimer::timeout, this, [this] {
        m_input.tick(m_clock.elapsed());
        if (!m_input.hasPending())
            m_tickTimer.stop();
    });

    m_minuteTimer.setInterval(1000);
    connect(&m_minuteTimer, &QTimer::timeout, this, &Session::updatePlayMinutes);
}

Session::~Session()
{
    // Emülasyon iş parçacığı kendi kapanışını yapar; burada yalnızca beklenir.
    m_running = false;
    if (m_thread) {
        m_thread->wait();
        m_thread.reset();
    }
    m_hwRender->teardown();   // GUI iş parçacığı: bağlamı bırak
}

void Session::setSystemId(const QString &id)
{
    m_systemId = id.toLower();
    const bool available = m_systemId == QLatin1String("n64")
                        || m_systemId == QLatin1String("dreamcast")
                        || m_systemId == QLatin1String("psp");
    QSettings settings(settingsPath(), QSettings::IniFormat);
    const QString key = QStringLiteral("retro/dpad/") + (m_systemId.isEmpty()
                                                         ? QStringLiteral("default")
                                                         : m_systemId);
    const QString stored = settings.value(key).toString();
    m_dpadAvailable = available;
    m_dpadStick = stored.isEmpty() ? true : stored != QLatin1String("dir");
    emit dpadChanged();
}

void Session::setDpadStick(bool stick)
{
    if (m_dpadStick == stick)
        return;
    m_dpadStick = stick;
    if (m_dpadAvailable) {
        QSettings settings(settingsPath(), QSettings::IniFormat);
        const QString key = QStringLiteral("retro/dpad/") + m_systemId;
        settings.setValue(key, stick ? QStringLiteral("stick") : QStringLiteral("dir"));
        settings.sync();
    }
    if (!stick) {
        // Yön moduna geçerken çubuğu sıfırla.
        m_dpadDown = 0;
        m_host.setAnalog(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, 0);
        m_host.setAnalog(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, 0);
    }
    emit dpadChanged();
}

int Session::playSeconds() const
{
    qint64 ms = m_playAccumMs;
    if (m_playClock.isValid())
        ms += m_playClock.elapsed();
    return int(ms / 1000);
}

void Session::updatePlayMinutes()
{
    qint64 ms = m_playAccumMs;
    if (m_playClock.isValid())
        ms += m_playClock.elapsed();
    const int minutes = int(ms / 60000);
    if (minutes == m_playMinutes)
        return;
    m_playMinutes = minutes;
    emit playMinutesChanged();
}

bool Session::runOnEmuThread(std::function<void()> fn)
{
    if (!fn)
        return false;

    // İş parçacığı yoksa çağıranın iş parçacığında çalıştır.
    if (!m_thread || !m_thread->isRunning()) {
        try {
            fn();
            return true;
        } catch (...) {
            return false;
        }
    }
    if (QThread::currentThread() == m_thread.get()) {
        try {
            fn();
            return true;
        } catch (...) {
            return false;
        }
    }

    auto promise = std::make_shared<std::promise<bool>>();
    auto future = promise->get_future();
    {
        std::lock_guard<std::mutex> lock(m_cmdMutex);
        if (!m_acceptCommands)
            return false;   // döngü bitti: komut reddedilir, sonsuza kadar beklenmez
        m_commands.emplace_back([fn = std::move(fn), promise]() mutable {
            try {
                fn();
                promise->set_value(true);
            } catch (...) {
                promise->set_value(false);
            }
        });
    }
    return future.get();
}

void Session::processCommands()
{
    std::deque<std::function<void()>> pending;
    {
        std::lock_guard<std::mutex> lock(m_cmdMutex);
        pending.swap(m_commands);
    }
    for (auto &cmd : pending)
        cmd();
}

bool Session::start(const QString &corePath, const QString &romPath, QString *error)
{
    m_host.setHwHost(m_hwRender.get());
    // Bağlam GUI iş parçacığında hazırlanır, yüklemeden önce emülasyon iş
    // parçacığına taşınır: çekirdek tek bir iş parçacığında yüklenip çalışır.
    if (m_renderWindow)
        m_hwRender->prepare(m_renderWindow);

    m_pendingCore = corePath;
    m_pendingRom = romPath;
    {
        std::lock_guard<std::mutex> lock(m_loadMutex);
        m_loadDone = false;
        m_loadOk = false;
        m_loadError.clear();
    }

    m_running = true;
    m_thread.reset(QThread::create([this] { emulationMain(); }));
    m_thread->setObjectName("konsolos-emu");
    if (m_hwRender->prepared())
        m_hwRender->moveToThread(m_thread.get());
    m_thread->start(QThread::HighPriority);

    // Yükleme bitene kadar bekle; hatalar eskisi gibi döner.
    QString loadError;
    bool ok = false;
    {
        std::unique_lock<std::mutex> lock(m_loadMutex);
        m_loadCv.wait(lock, [this] { return m_loadDone; });
        ok = m_loadOk;
        loadError = m_loadError;
    }

    if (!ok) {
        m_running = false;
        if (m_thread) {
            m_thread->wait();
            m_thread.reset();
        }
        if (error)
            *error = loadError.isEmpty() ? QStringLiteral("çekirdek yüklenemedi") : loadError;
        return false;
    }

    m_playAccumMs = 0;
    m_playMinutes = 0;
    m_playClock.start();
    m_minuteTimer.start();
    emit slotsChanged();
    return true;
}

void Session::emulationMain()
{
    QString loadError;
    const bool ok = loadSession(&loadError);
    {
        std::lock_guard<std::mutex> lock(m_loadMutex);
        m_loadOk = ok;
        m_loadError = ok ? QString() : loadError;
        m_loadDone = true;
    }
    m_loadCv.notify_all();

    if (!ok) {
        m_host.unload();
        handBackContext();
        return;
    }

    {
        std::lock_guard<std::mutex> lock(m_cmdMutex);
        m_acceptCommands = true;
    }

    runLoop();
    shutdownSession();
    handBackContext();
}

bool Session::loadSession(QString *error)
{
    std::string err;
    m_host.setDirectories((m_dataDir + "/system").toStdString(),
                          (m_dataDir + "/saves").toStdString());
    if (!m_host.loadCore(m_pendingCore.toStdString(), &err)
        || !m_host.loadGame(m_pendingRom.toStdString(), &err)) {
        if (error) *error = QString::fromStdString(err);
        return false;
    }
    m_romPath = m_pendingRom;
    m_title = m_romPath.isEmpty() ? QStringLiteral("oyunsuz")
                                  : QFileInfo(m_romPath).completeBaseName();
    if (m_title.isEmpty())
        m_title = QStringLiteral("oyun");
    m_safeTitle = konsolos::savepaths::safeName(m_title);
    // Eski düzendeki SRAM yalnızca boyutu çekirdeğin kayıt RAM'iyle aynıysa okunur.
    const qint64 ramSize = qint64(m_host.memoryData(RETRO_MEMORY_SAVE_RAM).size());
    const QString sram = konsolos::savepaths::readableSramPath(
        m_dataDir, m_systemId, saveTitle(), ramSize);
    m_host.readSram(sram.toStdString());
    // Yazma hep yeni düzene gider; klasör yoksa pil kaydı sessizce kaybolurdu.
    if (!QDir().mkpath(QFileInfo(sramPath()).absolutePath()))
        std::fprintf(stderr, "konsolos-retro: kayıt klasörü oluşturulamadı\n");

    const double inRate = m_host.avInfo().timing.sample_rate;
    m_audioInRate = inRate > 0 ? inRate : 48000.0;
    m_audio.setInputRate(m_audioInRate);

    m_diskCount = int(m_host.diskCount());
    m_diskIndex = int(m_host.diskIndex());

    // GPU hedefleri ve context_reset yükleme aşamasında kurulur: FBO açılamazsa
    // oturum hiç başlamaz.
    if (!m_host.beginHardware()) {
        if (error)
            *error = QStringLiteral("GPU görüntü hedefleri oluşturulamadı");
        return false;
    }

    // Durum desteği emülasyon iş parçacığında ölçülür; arayüz önbelleği okur.
    m_stateSupported.store(m_host.stateSupported());
    return true;
}

void Session::shutdownSession()
{
    {
        std::lock_guard<std::mutex> lock(m_cmdMutex);
        m_acceptCommands = false;
    }
    processCommands();                            // kalan komutlar
    m_host.writeSram(sramPath().toStdString());   // SRAM
    m_host.endHardware();                         // context_destroy
    m_host.unload();                              // unload_game, deinit, dlclose
}

void Session::handBackContext()
{
    if (!m_hwRender->prepared())
        return;
    QCoreApplication *app = QCoreApplication::instance();
    if (app)
        m_hwRender->moveToThread(app->thread());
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
    const konsolos::AudioStats s = m_audio.takeStats();
    const bool forced = qEnvironmentVariableIntValue("KONSOLOS_AUDIO_LOG") == 1;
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

void Session::runLoop()
{
    using clock = std::chrono::steady_clock;

    double fps = m_host.avInfo().timing.fps > 0 ? m_host.avInfo().timing.fps : 60.0;
    auto frame = std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(1.0 / fps));
    auto next = clock::now();
    QElapsedTimer sramTimer, statTimer;
    sramTimer.start();
    statTimer.start();

    while (m_running) {
        processCommands();

        if (m_pauseRequested) {
            if (!m_idle) {
                // Duraklamaya girerken SRAM'i bir kez yaz: 30 sn'lik döngü burada çalışmaz.
                m_host.writeSramIfChanged(sramPath().toStdString());
                m_stateSupported.store(m_host.stateSupported());
            }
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

        // PAL geçişinde kare hızı değişir: kare süresini yeniden hesapla.
        const double liveFps = m_host.avInfo().timing.fps;
        if (liveFps > 0 && liveFps != fps) {
            fps = liveFps;
            frame = std::chrono::duration_cast<clock::duration>(
                std::chrono::duration<double>(1.0 / fps));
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
            m_host.writeSramIfChanged(sramPath().toStdString());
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
    if (m_playClock.isValid()) {
        m_playAccumMs += m_playClock.elapsed();
        m_playClock.invalidate();
    }
    m_input.setMenuOpen(true);   // oyuna giden tuşları bırak
    m_pauseRequested = true;
    while (!m_idle && m_running)  // iş parçacığının kare ortasında olmadığından emin ol
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    m_audio.flush();
    m_audio.setMuted(true);
    m_paused = true;
    updatePlayMinutes();
    refreshDisks();
    emit pausedChanged();
    emit slotsChanged();   // durum desteği duraklamada yeniden ölçüldü
}

void Session::resume()
{
    if (!m_paused) return;
    m_paused = false;
    m_exitFailed = false;
    m_idle = false;   // sonraki duraklama SRAM'i yeniden yazsın
    m_playClock.start();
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

bool Session::isDpadId(unsigned id)
{
    return id == RETRO_DEVICE_ID_JOYPAD_UP || id == RETRO_DEVICE_ID_JOYPAD_DOWN
        || id == RETRO_DEVICE_ID_JOYPAD_LEFT || id == RETRO_DEVICE_ID_JOYPAD_RIGHT;
}

void Session::setButton(unsigned id, bool down)
{
    if (m_dpadAvailable && m_dpadStick && isDpadId(id)) {
        unsigned bit = 0;
        switch (id) {
        case RETRO_DEVICE_ID_JOYPAD_UP: bit = 1; break;
        case RETRO_DEVICE_ID_JOYPAD_DOWN: bit = 2; break;
        case RETRO_DEVICE_ID_JOYPAD_LEFT: bit = 4; break;
        case RETRO_DEVICE_ID_JOYPAD_RIGHT: bit = 8; break;
        default: break;
        }
        if (down)
            m_dpadDown |= bit;
        else
            m_dpadDown &= ~bit;
        const int16_t x = ((m_dpadDown & 8) ? int16_t(0x7fff) : 0)
                        - ((m_dpadDown & 4) ? int16_t(0x7fff) : 0);
        // libretro analog Y: yukarı negatif, aşağı pozitif.
        const int16_t y = ((m_dpadDown & 2) ? int16_t(0x7fff) : 0)
                        - ((m_dpadDown & 1) ? int16_t(0x7fff) : 0);
        m_host.setAnalog(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, x);
        m_host.setAnalog(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, y);
        return;
    }
    m_host.setButton(id, down);
}

void Session::setAnalog(unsigned index, unsigned id, int16_t value)
{
    m_host.setAnalog(index, id, value);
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

void Session::refreshDisks()
{
    int count = 0;
    int index = 0;
    runOnEmuThread([this, &count, &index] {
        count = int(m_host.diskCount());
        index = int(m_host.diskIndex());
    });
    if (count == m_diskCount && index == m_diskIndex)
        return;
    m_diskCount = count;
    m_diskIndex = index;
    emit disksChanged();
}

bool Session::selectDisk(int index)
{
    if (index < 0 || index >= m_diskCount)
        return false;
    if (!m_paused)
        pause();

    bool ok = false;
    int now = m_diskIndex;
    runOnEmuThread([this, index, &ok, &now] {
        ok = m_host.selectDisk(unsigned(index));
        now = int(m_host.diskIndex());
    });
    if (now != m_diskIndex) {
        m_diskIndex = now;
        emit disksChanged();
    }
    return ok;
}

QString Session::saveTitle() const
{
    return m_safeTitle.isEmpty() ? QStringLiteral("oyunsuz") : m_safeTitle;
}

QString Session::sramPath() const
{
    return konsolos::savepaths::sramPath(m_dataDir, m_systemId, saveTitle());
}

QString Session::slotBase(int slot) const
{
    return konsolos::savepaths::slotBase(m_dataDir, m_systemId, saveTitle(), slot);
}

bool Session::saveState(int slot)
{
    const bool wasPaused = m_paused;
    pause();

    std::vector<uint8_t> data;
    konsolos::VideoFrame frame;
    bool haveFrame = false;
    const bool ran = runOnEmuThread([&] {
        data = m_host.saveState();
        haveFrame = m_host.grabFrame(frame);
    });
    if (!ran || data.empty()) {
        std::fprintf(stderr, "konsolos-retro: durum kaydedilemedi (yuva %d)\n", slot);
        if (!wasPaused) resume();
        return false;
    }

    const QString base = slotBase(slot);
    const QString dir = QFileInfo(base).absolutePath();
    if (!QDir().mkpath(dir)) {
        std::fprintf(stderr, "konsolos-retro: durum dizini oluşturulamadı (%s)\n",
                     dir.toStdString().c_str());
        if (!wasPaused) resume();
        return false;
    }

    std::string err;
    if (!writeAtomic(base + ".state", data.data(), data.size(), &err)) {
        std::fprintf(stderr, "konsolos-retro: durum yazılamadı (%s): %s\n",
                     (base + ".state").toStdString().c_str(), err.c_str());
        if (!wasPaused) resume();
        return false;
    }

    if (haveFrame && frame.width > 0 && frame.height > 0
        && frame.pixels.size() >= size_t(frame.width) * frame.height) {
        const QImage source(reinterpret_cast<const uchar *>(frame.pixels.data()),
                            int(frame.width), int(frame.height),
                            int(frame.width) * 4, QImage::Format_RGB32);
        if (!source.isNull()) {
            const QImage thumb = source.scaled(160, 120, Qt::IgnoreAspectRatio,
                                               Qt::SmoothTransformation)
                                     .convertToFormat(QImage::Format_RGB32)
                                     .copy();
            QByteArray png;
            QBuffer buffer(&png);
            if (!buffer.open(QIODevice::WriteOnly) || !thumb.save(&buffer, "PNG")) {
                std::fprintf(stderr, "konsolos-retro: küçük resim kodlanamadı (yuva %d)\n", slot);
                if (!wasPaused) resume();
                return false;
            }
            buffer.close();
            if (!writeAtomic(base + ".png", png, &err)) {
                std::fprintf(stderr, "konsolos-retro: küçük resim yazılamadı (%s): %s\n",
                             (base + ".png").toStdString().c_str(), err.c_str());
                if (!wasPaused) resume();
                return false;
            }
        }
    }

    QJsonObject meta;
    meta.insert("time", QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    meta.insert("core", coreName(m_host));
    meta.insert("coreVersion", coreVersion(m_host));
    meta.insert("game", m_safeTitle.isEmpty() ? QStringLiteral("oyunsuz") : m_safeTitle);
    meta.insert("size", qint64(data.size()));
    const QByteArray json = QJsonDocument(meta).toJson(QJsonDocument::Compact);
    if (!writeAtomic(base + ".json", json, &err)) {
        std::fprintf(stderr, "konsolos-retro: durum bilgisi yazılamadı (%s): %s\n",
                     (base + ".json").toStdString().c_str(), err.c_str());
        if (!wasPaused) resume();
        return false;
    }

    if (!wasPaused) resume();
    emit slotsChanged();
    return true;
}

bool Session::saveScreenshot()
{
    konsolos::VideoFrame frame;
    bool have = false;
    const bool ran = runOnEmuThread([&] { have = m_host.grabFrame(frame); });
    if (!ran || !have || frame.width == 0 || frame.height == 0) {
        emit screenshotFailed(QCoreApplication::translate("Session", "Ekran görüntüsü alınamadı"));
        return false;
    }

    // pixels uint32_t sayısıdır; satır başına bayt = genişlik * 4.
    if (frame.pixels.size() < size_t(frame.width) * size_t(frame.height)) {
        emit screenshotFailed(QCoreApplication::translate("Session", "Ekran görüntüsü alınamadı"));
        return false;
    }

    const qsizetype stride = qsizetype(frame.width) * 4;
    const QImage view(reinterpret_cast<const uchar *>(frame.pixels.data()),
                      int(frame.width), int(frame.height), stride, QImage::Format_RGB32);
    const QImage shot = view.copy();   // çekirdek arabelleğinden derin kopya
    if (shot.isNull()) {
        emit screenshotFailed(QCoreApplication::translate("Session", "Ekran görüntüsü alınamadı"));
        return false;
    }

    const QString dir = m_dataDir + "/screenshots";
    if (!QDir().mkpath(dir)) {
        emit screenshotFailed(QCoreApplication::translate("Session", "Ekran görüntüsü alınamadı"));
        return false;
    }

    const QString title = m_safeTitle.isEmpty() ? QStringLiteral("oyunsuz") : m_safeTitle;
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString path = dir + "/" + title + "-" + stamp + ".png";

    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !shot.save(&buffer, "PNG")) {
        std::fprintf(stderr, "konsolos-retro: ekran görüntüsü kodlanamadı\n");
        emit screenshotFailed(QCoreApplication::translate("Session", "Ekran görüntüsü alınamadı"));
        return false;
    }
    buffer.close();

    std::string err;
    if (!writeAtomic(path, png, &err)) {
        std::fprintf(stderr, "konsolos-retro: ekran görüntüsü yazılamadı (%s): %s\n",
                     path.toStdString().c_str(), err.c_str());
        emit screenshotFailed(QCoreApplication::translate("Session", "Ekran görüntüsü alınamadı"));
        return false;
    }

    emit screenshotSaved(path);
    return true;
}

int Session::loadState(int slot)
{
    return loadState(slot, false);
}

int Session::loadState(int slot, bool force)
{
    // Okuma: yeni düzen varsa o; yoksa eski düzen yalnızca aynı çekirdeğe aitse.
    const QString base = konsolos::savepaths::readableSlotBase(
        m_dataDir, m_systemId, saveTitle(), slot, coreName(m_host));
    if (base.isEmpty())
        return LoadMissing;

    if (!force) {
        const QJsonObject meta = readJson(base + ".json");
        if (meta.contains("coreVersion")
            && meta.value("coreVersion").toString() != coreVersion(m_host))
            return LoadVersionMismatch;
    }

    QFile f(base + ".state");
    if (!f.open(QIODevice::ReadOnly))
        return LoadFailed;
    const QByteArray bytes = f.readAll();
    if (bytes.isEmpty())
        return LoadFailed;

    const std::vector<uint8_t> data(bytes.begin(), bytes.end());
    const bool wasPaused = m_paused;
    pause();
    bool ok = false;
    const bool ran = runOnEmuThread([&] { ok = m_host.loadState(data); });
    if (!wasPaused) resume();
    return (ran && ok) ? LoadOk : LoadFailed;
}

int Session::resumeAutoState()
{
    return loadState(0);
}

int Session::resumeAutoState(bool force)
{
    return loadState(0, force);
}

QVariantList Session::saveSlots() const
{
    const QString version = coreVersion(m_host);
    const QString core = coreName(m_host);
    QVariantList out;
    for (int slot = 1; slot <= 3; ++slot) {
        const QString base = konsolos::savepaths::readableSlotBase(
            m_dataDir, m_systemId, saveTitle(), slot, core);
        const bool exists = !base.isEmpty();
        const QJsonObject meta = exists ? readJson(base + ".json") : QJsonObject();

        QVariantMap item;
        item.insert("slot", slot);
        item.insert("exists", exists);

        const QDateTime stamp = QDateTime::fromString(meta.value("time").toString(), Qt::ISODate);
        item.insert("time", stamp.isValid() ? stamp.toLocalTime() : QDateTime());

        QUrl thumbnail;
        if (exists) {
            const QFileInfo pngInfo(base + ".png");
            if (pngInfo.exists()) {
                thumbnail = QUrl::fromLocalFile(base + ".png");
                thumbnail.setQuery(QStringLiteral("v=%1")
                                       .arg(pngInfo.lastModified().toMSecsSinceEpoch()));
            }
        }
        item.insert("thumbnail", thumbnail);

        const bool mismatch = meta.contains("coreVersion")
                           && meta.value("coreVersion").toString() != version;
        item.insert("versionMismatch", mismatch);
        out.append(item);
    }
    return out;
}

bool Session::hasAutoState() const
{
    return !konsolos::savepaths::readableSlotBase(
                m_dataDir, m_systemId, saveTitle(), 0, coreName(m_host)).isEmpty();
}

bool Session::stateSupported() const
{
    return m_stateSupported.load();
}

void Session::flushSram()
{
    // Pil kaydı: SRAM'i hemen diske yaz, çıkışta oyun içi kayıt kaybolmasın.
    runOnEmuThread([this] { m_host.writeSram(sramPath().toStdString()); });
}

void Session::saveAndQuit()
{
    const bool retry = m_exitFailed;
    m_exitFailed = false;
    pause();

    QString failure;
    if (!retry && stateSupported() && !saveState(0))
        failure = QCoreApplication::translate(
            "Session", "Durum kaydedilemedi; tekrar basarsanız yine de çıkılır");

    bool sramOk = false;
    runOnEmuThread([this, &sramOk] { sramOk = m_host.writeSram(sramPath().toStdString()); });
    if (!sramOk && failure.isEmpty())
        failure = QCoreApplication::translate(
            "Session", "SRAM yazılamadı; tekrar basarsanız yine de çıkılır");

    if (failure.isEmpty() || retry) {
        emit quitRequested();
        return;
    }
    m_exitFailed = true;   // ikinci basışta yine de çıkılır
    emit saveFailed(failure);
}

bool Session::loadInputMap(const QString &jsonPath)
{
    QFile f(jsonPath);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject keys = QJsonDocument::fromJson(f.readAll()).object().value("keys").toObject();

    std::unordered_map<uint32_t, unsigned> map;
    std::unordered_map<uint32_t, konsolos::InputMapper::AnalogTarget> analog;
    std::unordered_map<uint32_t, QString> names;
    m_mappedKeys.clear();
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        const std::string name = it.key().toStdString();
        const std::string target = it.value().toString().toStdString();
        uint32_t code = 0;
        if (!konsolos::evdevCodeFromName(name, &code)) {
            std::fprintf(stderr, "konsolos-retro: input.json: bilinmeyen tuş \"%s\"\n",
                         name.c_str());
            continue;
        }
        unsigned id = 0;
        if (konsolos::retroButtonFromName(target, &id)) {
            map[code] = id;
            m_mappedKeys.insert(code);
            const QString label = konsolosButtonName(id);
            if (!label.isEmpty())
                names[code] = label;
            continue;
        }
        unsigned index = 0;
        int16_t sign = 1;
        if (konsolos::analogTargetFromName(target, &index, &id, &sign)) {
            analog[code] = konsolos::InputMapper::AnalogTarget{index, id, sign};
            m_mappedKeys.insert(code);
            continue;
        }
        std::fprintf(stderr, "konsolos-retro: input.json: bilinmeyen hedef \"%s\"\n",
                     target.c_str());
    }
    m_keyButtons = std::move(names);
    m_input.setMap(std::move(map));
    m_input.setAnalogMap(std::move(analog));
    return !m_mappedKeys.empty();
}

QString Session::buttonForKey(int nativeScanCode) const
{
    const uint32_t code = uint32_t(nativeScanCode) - uint32_t(konsolosScancodeOffset());
    const auto it = m_keyButtons.find(code);
    return it == m_keyButtons.end() ? QString() : it->second;
}

bool Session::handleKey(QKeyEvent *ev)
{
    const quint32 code = quint32(ev->nativeScanCode()) - quint32(konsolosScancodeOffset());
    const bool down = ev->type() == QEvent::KeyPress;

    if (ev->isAutoRepeat())
        return m_mappedKeys.count(code) != 0;

    const bool consumed = m_input.keyEvent(code, down, m_clock.elapsed());
    if (m_input.hasPending() && !m_tickTimer.isActive())
        m_tickTimer.start();
    return consumed;
}
