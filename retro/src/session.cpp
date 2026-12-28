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

#include <algorithm>
#include <chrono>
#include <cmath>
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

    m_rewindEnabled = QSettings(settingsPath(), QSettings::IniFormat)
                          .value(QStringLiteral("retro/rewind"), true).toBool();

    m_clock.start();
    m_tickTimer.setInterval(10);
    connect(&m_tickTimer, &QTimer::timeout, this, [this] {
        m_input.tick(m_clock.elapsed());
        if (!m_input.hasPending())
            m_tickTimer.stop();
    });

    konsolos::Achievements::Listener listener;
    listener.changed = [this] { emit achievementsChanged(); };
    listener.earned = [this](const konsolos::Achievement &a) {
        emit achievementEarned({{QStringLiteral("title"), a.title}, {QStringLiteral("points"), a.points},
                                {QStringLiteral("badge"), a.badge}});
    };
    listener.notice = [this](const QString &text) { emit notice(text); };
    m_achievements = std::make_unique<konsolos::Achievements>(
        m_host, [this](std::function<void()> work) { postToEmuThread(std::move(work)); }, std::move(listener));

    m_minuteTimer.setInterval(1000);
    connect(&m_minuteTimer, &QTimer::timeout, this, &Session::updatePlayMinutes);
}

Session::~Session()
{
    // The emulation thread shuts itself down; here we only wait.
    m_running = false;
    if (m_thread) {
        m_thread->wait();
        m_thread.reset();
    }
    m_hwRender->teardown();   // GUI thread: let go of the context
}

void Session::setSystemId(const QString &id)
{
    m_systemId = id.toLower();
    m_hasStick = m_systemId == QLatin1String("n64")
              || m_systemId == QLatin1String("dreamcast")
              || m_systemId == QLatin1String("psp");
    const QSettings settings(settingsPath(), QSettings::IniFormat);
    m_layout.setArrowsBefore(settings.value(QStringLiteral("retro/dpad/") + m_systemId).toString());
    openKeys({});
}

void Session::openKeys(const QString &game)
{
    m_layout.open(QFileInfo(settingsPath()).path() + QStringLiteral("/retro/buttons.json"), m_systemId, game);
    applyKeys();
}

// Hands the layout of this game to the mapper. Menu buttons are not affected (buttonForKey).
void Session::applyKeys()
{
    std::unordered_map<uint32_t, unsigned> map;
    std::unordered_map<uint32_t, konsolos::InputMapper::AnalogTarget> analog;
    m_mappedKeys = m_menuKeys;
    for (const auto &[key, button] : m_layout.map(konsolos::KeyLayout::Game)) {
        unsigned index = 0;
        unsigned id = 0;
        int16_t sign = 1;
        if (konsolos::retroButtonFromName(button, &id))
            map[key] = id;
        else if (konsolos::analogTargetFromName(button, &index, &id, &sign))
            analog[key] = konsolos::InputMapper::AnalogTarget{index, id, sign};
        else
            continue;
        m_mappedKeys.insert(key);
    }
    // A controller has every button; nothing about it depends on the layout of the keys.
    for (unsigned id = 0; id <= RETRO_DEVICE_ID_JOYPAD_R3; ++id) {
        map[konsolos::kPadCode + id] = id;
        if (isDpadId(id))
            map[konsolos::kPadStickCode + id] = id;
    }
    m_input.setMap(std::move(map));
    m_input.setAnalogMap(std::move(analog));

    // Whatever the arrow keys held is let go, in both its forms.
    const QString mode = m_layout.arrows(konsolos::KeyLayout::Game);
    m_arrowsStick = m_hasStick && mode != QLatin1String("dir");
    m_arrowsDir = !m_hasStick || mode != QLatin1String("stick");
    m_dpadDown = 0;
    m_host.setAnalog(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, 0);
    m_host.setAnalog(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, 0);
    for (const unsigned id : {RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN,
                              RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_RIGHT})
        m_host.setButton(id, false);
    emit keysChanged();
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

    // Without a thread, run in the caller's thread.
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
            return false;   // the loop has ended: refuse the command instead of waiting forever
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
    // The context is prepared on the GUI thread and moved to the emulation thread before
    // loading: a core is loaded and run in a single thread.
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

    // Wait until loading has finished; errors are returned as before.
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
            *error = loadError.isEmpty() ? tr("çekirdek yüklenemedi") : loadError;
        return false;
    }

    openKeys(saveTitle());
    m_cheats.open(m_dataDir, m_systemId, saveTitle(), m_romPath);
    if (m_cheats.active() > 0)
        applyCheats();
    m_achievements->start(m_systemId, m_romPath, QFileInfo(settingsPath()).path() + QStringLiteral("/retro/achievements.json"));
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

// CoreHost does not know Qt and reports errors in English; the ones a user can meet
// are translated here. Anything else (a message from dlopen) is shown as it is.
QString Session::loadErrorText(const std::string &error)
{
    if (error == "retro_* functions are missing from the core")
        return tr("çekirdekte eksik retro_* işlevi");
    if (error == "unexpected libretro API version")
        return tr("beklenmeyen libretro API sürümü");
    if (error == "could not read the game file")
        return tr("oyun dosyası okunamadı");
    if (error == "the core did not load the game")
        return tr("çekirdek oyunu yüklemedi");
    return QString::fromStdString(error);
}

bool Session::loadSession(QString *error)
{
    std::string err;
    m_host.setDirectories((m_dataDir + "/system").toStdString(),
                          (m_dataDir + "/saves").toStdString());
    if (!m_host.loadCore(m_pendingCore.toStdString(), &err)
        || !m_host.loadGame(m_pendingRom.toStdString(), &err)) {
        if (error) *error = loadErrorText(err);
        return false;
    }
    m_romPath = m_pendingRom;
    m_title = m_romPath.isEmpty() ? QStringLiteral("oyunsuz")
                                  : QFileInfo(m_romPath).completeBaseName();
    if (m_title.isEmpty())
        m_title = QStringLiteral("oyun");
    m_safeTitle = konsolos::savepaths::safeName(m_title);
    // SRAM in the old layout is read only if its size equals the core's save RAM.
    const qint64 ramSize = qint64(m_host.memoryData(RETRO_MEMORY_SAVE_RAM).size());
    const QString sram = konsolos::savepaths::readableSramPath(
        m_dataDir, m_systemId, saveTitle(), ramSize);
    m_host.readSram(sram.toStdString());
    // Writing always uses the new layout; without the folder a battery save would be lost silently.
    if (!QDir().mkpath(QFileInfo(sramPath()).absolutePath()))
        std::fprintf(stderr, "konsolos-retro: could not create the save folder\n");

    const double inRate = m_host.avInfo().timing.sample_rate;
    m_audioInRate = inRate > 0 ? inRate : 48000.0;
    m_audio.setInputRate(m_audioInRate);

    m_diskCount = int(m_host.diskCount());
    m_diskIndex = int(m_host.diskIndex());

    // The GPU targets and context_reset are set up while loading: if the FBO cannot be
    // created, the session does not start at all.
    if (!m_host.beginHardware()) {
        if (error)
            *error = tr("GPU görüntü hedefleri oluşturulamadı");
        return false;
    }

    // Support for states is measured on the emulation thread; the interface reads a cached value.
    m_stateSupported.store(m_host.stateSupported());
    // States of a core that draws with the GPU are large, and it has to finish drawing for each.
    m_rewindSupported = m_stateSupported && !m_host.hwActive();
    return true;
}

void Session::shutdownSession()
{
    {
        std::lock_guard<std::mutex> lock(m_cmdMutex);
        m_acceptCommands = false;
    }
    processCommands();                            // remaining commands
    m_achievements->stop();                       // reads the core's memory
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
        const size_t need = (frames + kChunk) * 2;  // number of int16 values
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
                 "underruns %llu (%llu frames), overruns %llu frames\n",
                 s.fillAvg, s.fillMin, s.fillMax, s.ratioMin, s.ratioMax,
                 static_cast<unsigned long long>(s.underrunEvents),
                 static_cast<unsigned long long>(s.underrunFrames),
                 static_cast<unsigned long long>(s.overrunFrames));
    std::fprintf(stderr,
                 "timing: late wake-ups %llu, longest delay %.1f ms, skipped %llu frames\n",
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
                // Write the SRAM once when entering a pause: the 30 s loop does not run here.
                m_host.writeSramIfChanged(sramPath().toStdString());
                m_stateSupported.store(m_host.stateSupported());
            }
            m_idle = true;
            m_achievements->idle();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            next = clock::now();
            continue;
        }
        m_idle = false;

        const bool rewinding = m_rewindHeld;
        int step = 1;   // how many frames long this round lasts
        if (rewinding) {
            // Twice as fast as it was played, however far apart the states are.
            step = std::max(1, m_rewindEvery / 2);
            stepBack();
            m_wasRewinding = true;
        } else {
            if (m_wasRewinding) {
                m_wasRewinding = false;
                m_achievements->jumped();
            }
            const int speed = m_fastHeld ? std::max<int>(kFastHeld, m_fastForward) : m_fastForward.load();
            for (int i = 0; i < speed; ++i) {
                m_host.runFrame();
                m_achievements->frame();
            }
            keepForRewind(speed, 1000.0 / fps);
        }
        emit frameReady();

        const size_t frames = drainHostAudio();

        const double inRate = m_host.avInfo().timing.sample_rate;
        if (inRate > 0 && inRate != m_audioInRate) {
            m_audioInRate = inRate;
            m_audio.setInputRate(inRate);
        }

        // Switching to PAL changes the frame rate: recalculate the frame duration.
        const double liveFps = m_host.avInfo().timing.fps;
        if (liveFps > 0 && liveFps != fps) {
            fps = liveFps;
            frame = std::chrono::duration_cast<clock::duration>(
                std::chrono::duration<double>(1.0 / fps));
        }

        if (m_fastForward > 1 || m_fastHeld || rewinding) {
            if (!m_audioDropping) {
                m_audioDropping = true;
                m_host.setFastForward(true);
            }
            m_audio.setMuted(true);  // fast forward and rewinding: drop the samples
        } else {
            if (m_audioDropping) {
                m_audioDropping = false;
                m_host.setFastForward(false);
                m_audio.flush();       // do not unmute before dropping stale samples
                m_audio.setMuted(false);
            }
            m_audio.pushFrame(m_audioScratch.data(), frames);
        }

        // Timing follows a fixed clock; the sound adapts to it with dynamic rate control.
        if (sramTimer.elapsed() > 30000) {
            m_host.writeSramIfChanged(sramPath().toStdString());
            sramTimer.restart();
        }
        if (statTimer.elapsed() > 5000) {
            reportAudioStats();
            statTimer.restart();
        }
        next += frame * step;
        std::this_thread::sleep_until(next);

        // Measures late wake-ups: after a long delay we do not chase the frames that piled up.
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

void Session::postToEmuThread(std::function<void()> fn)
{
    std::lock_guard<std::mutex> lock(m_cmdMutex);
    if (m_acceptCommands)
        m_commands.push_back(std::move(fn));
}

QVariantMap Session::achievements() const
{
    static const char *const names[] = {"signedOut", "signingIn", "loading", "ready", "noGame", "offline"};
    const konsolos::Achievements::State state = m_achievements->state();
    return {{QStringLiteral("available"), konsolos::Achievements::available(m_systemId)},
            {QStringLiteral("status"), QString::fromLatin1(names[state.status])},
            {QStringLiteral("user"), state.user},
            {QStringLiteral("message"), state.message},
            {QStringLiteral("game"), state.game},
            {QStringLiteral("unlocked"), state.unlocked},
            {QStringLiteral("total"), int(state.list.size())},
            {QStringLiteral("points"), state.points},
            {QStringLiteral("pointsUnlocked"), state.pointsUnlocked}};
}

QVariantList Session::achievementList() const
{
    QVariantList rows;
    const konsolos::Achievements::State state = m_achievements->state();
    for (const konsolos::Achievement &a : state.list)
        rows << QVariantMap{{QStringLiteral("title"), a.title}, {QStringLiteral("description"), a.description},
                            {QStringLiteral("progress"), a.progress}, {QStringLiteral("badge"), a.badge},
                            {QStringLiteral("points"), a.points}, {QStringLiteral("unlocked"), a.unlocked}};
    return rows;
}

void Session::signInToAchievements(const QString &user, const QString &password)
{
    m_achievements->signIn(user, password);
}

void Session::signOutOfAchievements()
{
    m_achievements->signOut();
}

void Session::applyCheats()
{
    std::vector<std::string> codes;
    for (const konsolos::Cheat &cheat : m_cheats.cheats()) {
        if (cheat.on)
            codes.push_back(cheat.code.toStdString());
    }
    runOnEmuThread([this, &codes] { m_host.setCheats(codes); });
    emit cheatsChanged();
}

QVariantList Session::cheats() const
{
    QVariantList list;
    for (const konsolos::Cheat &cheat : m_cheats.cheats())
        list << QVariantMap{{QStringLiteral("name"), cheat.name.isEmpty() ? cheat.code : cheat.name},
                            {QStringLiteral("code"), cheat.code},
                            {QStringLiteral("on"), cheat.on}};
    return list;
}

bool Session::addCheat(const QString &name, const QString &code)
{
    if (!m_cheats.add(name, code))
        return false;
    applyCheats();
    return true;
}

void Session::removeCheat(int index)
{
    if (m_cheats.remove(index))
        applyCheats();
}

void Session::setCheat(int index, bool on)
{
    if (m_cheats.set(index, on))
        applyCheats();
}

// Saves a state every few frames. How many depends on how long it takes: at most a
// twentieth of the time goes to it.
void Session::keepForRewind(int framesRun, double frameMs)
{
    if (!m_rewindEnabled || !m_rewindSupported) {
        if (m_rewind.count() > 0)
            m_rewind.clear();
        return;
    }
    m_rewindFrames += framesRun;
    if (m_rewindFrames < m_rewindEvery)
        return;
    m_rewindFrames = 0;

    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    m_rewindState = m_host.saveState();
    m_rewind.push(m_rewindState);
    const double ms = std::chrono::duration<double, std::milli>(clock::now() - start).count();

    m_rewindCost = m_rewindCost == 0.0 ? ms : m_rewindCost * 0.9 + ms * 0.1;
    m_rewindEvery = std::clamp(int(std::ceil(m_rewindCost / (frameMs * 0.05))), 2, 30);
    m_rewindSlow = ms > frameMs * 0.6 ? m_rewindSlow + 1 : 0;
    if (m_rewindState.empty() || m_rewindSlow >= 5) {
        std::fprintf(stderr, "konsolos-retro: no rewinding here (%zu bytes, %.1f ms)\n", m_rewindState.size(), ms);
        m_rewindSupported = false;
        m_rewind.clear();
        emit rewindChanged();
    }
}

bool Session::stepBack()
{
    if (!m_rewind.pop(m_rewindState))
        return false;
    m_rewindFrames = 0;
    if (!m_host.loadState(m_rewindState))
        return false;
    m_host.runFrame();   // draws it
    return true;
}

void Session::setRewindEnabled(bool on)
{
    if (on == m_rewindEnabled)
        return;
    m_rewindEnabled = on;
    QSettings(settingsPath(), QSettings::IniFormat).setValue(QStringLiteral("retro/rewind"), on);
    emit rewindChanged();
}

void Session::shortcut(konsolos::InputMapper::Shortcut which, bool on)
{
    if (which == konsolos::InputMapper::Shortcut::Rewind) {
        if (on && (!m_rewindEnabled || !m_rewindSupported)) {
            emit rewindRefused();
            return;
        }
        if (m_rewindHeld.exchange(on) == on)
            return;
    } else if (m_fastHeld.exchange(on) == on) {
        return;
    }
    emit shortcutChanged();
    emit fastForwardChanged();   // the view starts its timing over
}

void Session::pause()
{
    if (m_paused) return;
    if (m_playClock.isValid()) {
        m_playAccumMs += m_playClock.elapsed();
        m_playClock.invalidate();
    }
    m_input.setMenuOpen(true);   // release the keys sent to the game
    for (unsigned player = 0; player < konsolos::CoreHost::kPlayers; ++player)
        m_host.releasePlayer(player);   // and what controllers hold
    m_dpadDown = 0;
    m_secondHeld = 0;
    m_pauseRequested = true;
    while (!m_idle && m_running)  // make sure the thread is not in the middle of a frame
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    m_audio.flush();
    m_audio.setMuted(true);
    m_paused = true;
    updatePlayMinutes();
    refreshDisks();
    emit pausedChanged();
    emit slotsChanged();   // support for states was measured again during the pause
}

void Session::resume()
{
    if (!m_paused) return;
    m_paused = false;
    m_exitFailed = false;
    m_idle = false;   // so that the next pause writes the SRAM again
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
    if (m_arrowsStick && !m_fromPad && isDpadId(id)) {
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
        // libretro analogue Y: up is negative, down is positive.
        const int16_t y = ((m_dpadDown & 2) ? int16_t(0x7fff) : 0)
                        - ((m_dpadDown & 1) ? int16_t(0x7fff) : 0);
        m_host.setAnalog(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, x);
        m_host.setAnalog(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, y);
        // Letting go is passed on: it may have been the arrow of a controller.
        if (!m_arrowsDir && down)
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
        m_rewind.clear();   // those states belong to the other disc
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
        std::fprintf(stderr, "konsolos-retro: could not create the state folder (%s)\n",
                     dir.toStdString().c_str());
        if (!wasPaused) resume();
        return false;
    }

    std::string err;
    if (!writeAtomic(base + ".state", data.data(), data.size(), &err)) {
        std::fprintf(stderr, "konsolos-retro: could not write the state (%s): %s\n",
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
                std::fprintf(stderr, "konsolos-retro: could not encode the thumbnail (slot %d)\n", slot);
                if (!wasPaused) resume();
                return false;
            }
            buffer.close();
            if (!writeAtomic(base + ".png", png, &err)) {
                std::fprintf(stderr, "konsolos-retro: could not write the thumbnail (%s): %s\n",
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
        std::fprintf(stderr, "konsolos-retro: could not write the state details (%s): %s\n",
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

    // pixels counts uint32_t values; bytes per line = width * 4.
    if (frame.pixels.size() < size_t(frame.width) * size_t(frame.height)) {
        emit screenshotFailed(QCoreApplication::translate("Session", "Ekran görüntüsü alınamadı"));
        return false;
    }

    const qsizetype stride = qsizetype(frame.width) * 4;
    const QImage view(reinterpret_cast<const uchar *>(frame.pixels.data()),
                      int(frame.width), int(frame.height), stride, QImage::Format_RGB32);
    const QImage shot = view.copy();   // deep copy from the core's buffer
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
        std::fprintf(stderr, "konsolos-retro: could not encode the screenshot\n");
        emit screenshotFailed(QCoreApplication::translate("Session", "Ekran görüntüsü alınamadı"));
        return false;
    }
    buffer.close();

    std::string err;
    if (!writeAtomic(path, png, &err)) {
        std::fprintf(stderr, "konsolos-retro: could not write the screenshot (%s): %s\n",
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
    // Reading: the new layout if it exists, otherwise the old one only if it belongs to the same core.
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
    const bool ran = runOnEmuThread([&] {
        ok = m_host.loadState(data);
        m_achievements->jumped();
    });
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
    // Battery save: write the SRAM to disk now, so that an in-game save is not lost on exit.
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
    m_exitFailed = true;   // the second press exits anyway
    emit saveFailed(failure);
}

bool Session::loadInputMap(const QString &jsonPath)
{
    QFile f(jsonPath);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject keys = QJsonDocument::fromJson(f.readAll()).object().value("keys").toObject();

    konsolos::KeyLayout::Map map;
    m_keyButtons.clear();
    m_menuKeys.clear();
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        const std::string name = it.key().toStdString();
        const std::string button = it.value().toString().toStdString();
        uint32_t code = 0;
        if (!konsolos::evdevCodeFromName(name, &code)) {
            std::fprintf(stderr, "konsolos-retro: input.json: unknown key \"%s\"\n", name.c_str());
            continue;
        }
        if (!konsolos::isButtonName(button)) {
            std::fprintf(stderr, "konsolos-retro: input.json: unknown button \"%s\"\n", button.c_str());
            continue;
        }
        map[code] = button;
        m_menuKeys.insert(code);
        unsigned id = 0;
        const QString label = konsolos::retroButtonFromName(button, &id) ? konsolosButtonName(id) : QString();
        if (!label.isEmpty())
            m_keyButtons[code] = label;
    }
    m_layout.setBase(std::move(map), !jsonPath.startsWith(QLatin1String(":/")));
    applyKeys();
    return !m_menuKeys.empty();
}

namespace {

// What stands on the key, for the list.
QString keyLabel(uint32_t key)
{
    const QString name = QString::fromStdString(konsolos::evdevNameFromCode(key)).mid(4);
    static const std::pair<const char *, const char *> signs[] = {
        {"MINUS", "-"}, {"EQUAL", "="}, {"SEMICOLON", ";"}, {"APOSTROPHE", "'"}, {"COMMA", ","}, {"DOT", "."},
        {"SLASH", "/"}, {"BACKSLASH", "\\"}, {"GRAVE", "`"}, {"LEFTBRACE", "["}, {"RIGHTBRACE", "]"},
        {"ENTER", "\u21b5"}, {"BACKSPACE", "\u2190"}, {"LEFTSHIFT", "Shift"}, {"RIGHTSHIFT", "Shift"},
        {"LEFTCTRL", "Ctrl"}, {"RIGHTCTRL", "Ctrl"}, {"LEFTALT", "Alt"}, {"RIGHTALT", "Alt"},
        {"TAB", "Tab"}, {"CAPSLOCK", "Caps"},
    };
    for (const auto &[from, to] : signs) {
        if (name == QLatin1String(from))
            return QString::fromUtf8(to);
    }
    return name == QLatin1String("SPACE") ? Session::tr("Boşluk") : name;
}

// In the order of the list. The arrows, START and SELECT are not in it.
const char *const kListedButtons[] = {
    "A", "B", "X", "Y", "L", "R", "L2", "R2", "L3", "R3",
    "RSTICK_UP", "RSTICK_DOWN", "RSTICK_LEFT", "RSTICK_RIGHT",
};

} // namespace

// The core's own name for a button. Cores write them in English; those of the consoles
// people know by name are translated. Empty when this core does not have the button.
QString Session::buttonLabel(const std::string &button) const
{
    unsigned id = 0;
    unsigned index = 0;
    int16_t sign = 0;
    const bool joypad = konsolos::retroButtonFromName(button, &id);
    if (!joypad && !konsolos::analogTargetFromName(button, &index, &id, &sign))
        return {};

    QString name;
    bool any = false;
    for (const konsolos::InputDescriptor &d : m_host.inputDescriptors()) {
        if (d.port != 0)
            continue;
        const unsigned device = d.device & RETRO_DEVICE_MASK;
        const bool asButton = device == RETRO_DEVICE_JOYPAD
                           || (device == RETRO_DEVICE_ANALOG && d.index == RETRO_DEVICE_INDEX_ANALOG_BUTTON);
        const bool asStick = device == RETRO_DEVICE_ANALOG && d.index != RETRO_DEVICE_INDEX_ANALOG_BUTTON;
        any = any || asButton;
        if (joypad ? asButton && d.id == id : asStick && d.index == index && d.id == id)
            name = QString::fromStdString(d.description).trimmed();
    }
    if (!any) {   // the core does not say what it has
        static const QStringList usual{"A", "B", "X", "Y", "L", "R", "L2", "R2"};
        const QString plain = QString::fromStdString(button);
        return usual.contains(plain) ? plain : QString();
    }
    // The four buttons of the N64 that only do something while the "C buttons mode" is held.
    if (name.isEmpty() || name.startsWith(QLatin1String("(C")))
        return {};

    if (!joypad) {
        if (name.endsWith(QLatin1String(" X")) || name.endsWith(QLatin1String(" Y")))
            name.chop(2);
        if (name == QLatin1String("Right Analog"))
            name = tr("Sağ çubuk");
        else if (name == QLatin1String("C Buttons"))
            name = tr("C tuşları");
        const char *arrow = id == RETRO_DEVICE_ID_ANALOG_X ? (sign < 0 ? "\u25c0" : "\u25b6")
                                                           : (sign < 0 ? "\u25b2" : "\u25bc");
        return name + QLatin1Char(' ') + QString::fromUtf8(arrow);
    }
    const std::pair<const char *, QString> known[] = {
        {"Cross", tr("Çarpı")}, {"Circle", tr("Daire")}, {"Square", tr("Kare")}, {"Triangle", tr("Üçgen")},
        {"A Button (C3)", QStringLiteral("A")}, {"B Button (C2)", QStringLiteral("B")},
        {"Z Trigger", tr("Z tetiği")}, {"L Shoulder", QStringLiteral("L")}, {"R Shoulder", QStringLiteral("R")},
        {"L Trigger", tr("Sol tetik")}, {"R Trigger", tr("Sağ tetik")},
        {"C Buttons Mode", tr("C tuşları (basılı tut)")},
    };
    for (const auto &[from, to] : known) {
        if (name == QLatin1String(from))
            return to;
    }
    return name;
}

QVariantList Session::keyRows(KeyScope scope) const
{
    const konsolos::KeyLayout::Map map = m_layout.map(layoutScope(scope));
    QVariantList rows;
    for (const char *button : kListedButtons) {
        const QString label = buttonLabel(button);
        if (label.isEmpty())
            continue;
        QStringList keys;
        for (const auto &[key, its] : map) {
            if (its == button)
                keys << keyLabel(key);
        }
        rows << QVariantMap{{QStringLiteral("button"), QString::fromLatin1(button)},
                            {QStringLiteral("label"), label},
                            {QStringLiteral("keys"), keys.join(QStringLiteral("  "))}};
    }
    return rows;
}

QVariantMap Session::assignKey(KeyScope scope, const QString &button, int nativeScanCode)
{
    const uint32_t key = uint32_t(nativeScanCode) - uint32_t(konsolosScancodeOffset());
    const auto done = m_layout.assign(layoutScope(scope), button.toStdString(), key);
    if (done.ok)
        applyKeys();
    return {{QStringLiteral("ok"), done.ok},
            {QStringLiteral("key"), keyLabel(key)},
            {QStringLiteral("otherKey"), done.otherKey ? keyLabel(done.otherKey) : QString()},
            {QStringLiteral("otherLabel"), done.otherKey ? buttonLabel(done.otherButton) : QString()}};
}

void Session::resetKeys(KeyScope scope)
{
    m_layout.reset(layoutScope(scope));
    if (scope == SystemKeys)
        QSettings(settingsPath(), QSettings::IniFormat).remove(QStringLiteral("retro/dpad/") + m_systemId);
    applyKeys();
}

void Session::setArrowKeys(KeyScope scope, const QString &mode)
{
    m_layout.setArrows(layoutScope(scope), mode);
    applyKeys();
}

QString Session::buttonForKey(int nativeScanCode) const
{
    const uint32_t code = uint32_t(nativeScanCode) - uint32_t(konsolosScancodeOffset());
    const auto it = m_keyButtons.find(code);
    return it == m_keyButtons.end() ? QString() : it->second;
}

bool Session::padButton(int player, unsigned id, bool down)
{
    if (player == 0) {
        m_fromPad = true;
        const bool consumed = m_input.keyEvent(konsolos::kPadCode + id, down, m_clock.elapsed());
        m_fromPad = false;
        if (m_input.hasPending() && !m_tickTimer.isActive())
            m_tickTimer.start();
        return consumed;
    }

    constexpr uint16_t menu = (1u << RETRO_DEVICE_ID_JOYPAD_SELECT) | (1u << RETRO_DEVICE_ID_JOYPAD_START);
    const uint16_t bit = uint16_t(1u << id);
    const bool wasBoth = (m_secondHeld & menu) == menu;
    m_secondHeld = down ? uint16_t(m_secondHeld | bit) : uint16_t(m_secondHeld & ~bit);
    if (!wasBoth && (m_secondHeld & menu) == menu) {
        toggleMenu();
        return true;
    }
    if (m_paused)
        return false;
    m_host.setButton(id, down, unsigned(player));
    return true;
}

bool Session::padAxis(int player, unsigned index, unsigned id, int16_t value)
{
    if (m_paused)
        return false;
    if (index != RETRO_DEVICE_INDEX_ANALOG_LEFT || m_hasStick) {
        m_host.setAnalog(index, id, value, unsigned(player));
        return true;
    }

    // No stick on this system: it moves the arrows. Two limits, so that it does not flicker.
    const bool x = id == RETRO_DEVICE_ID_ANALOG_X;
    const unsigned less = x ? RETRO_DEVICE_ID_JOYPAD_LEFT : RETRO_DEVICE_ID_JOYPAD_UP;
    const unsigned more = x ? RETRO_DEVICE_ID_JOYPAD_RIGHT : RETRO_DEVICE_ID_JOYPAD_DOWN;
    for (const auto &[button, amount] : {std::pair<unsigned, int>{less, -int(value)}, {more, int(value)}}) {
        if (amount > 9000 && amount < 14000)
            continue;
        const bool down = amount >= 14000;
        if (player == 0) {
            m_fromPad = true;
            m_input.keyEvent(konsolos::kPadStickCode + button, down, m_clock.elapsed());
            m_fromPad = false;
        } else {
            m_host.setButton(button, down, unsigned(player));
        }
    }
    return true;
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
