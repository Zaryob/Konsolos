#include "session.h"
#include "atomic_file.h"
#include "paths.h"

#include <QBuffer>
#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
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
    m_running = false;
    if (m_thread) {
        m_thread->wait();
        m_thread.reset();
    }
    m_host.writeSram(sramPath().toStdString());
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

    const bool onEmu = m_thread && QThread::currentThread() == m_thread.get();
    if (!m_running || !m_thread || !m_thread->isRunning() || onEmu) {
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
    std::string err;
    m_host.setDirectories((m_dataDir + "/system").toStdString(),
                          (m_dataDir + "/saves").toStdString());
    if (!m_host.loadCore(corePath.toStdString(), &err)
        || !m_host.loadGame(romPath.toStdString(), &err)) {
        if (error) *error = QString::fromStdString(err);
        return false;
    }
    m_romPath = romPath;
    m_title = romPath.isEmpty() ? QStringLiteral("oyunsuz")
                                : QFileInfo(romPath).completeBaseName();
    if (m_title.isEmpty())
        m_title = QStringLiteral("oyun");
    m_safeTitle = safeName(m_title);
    m_host.readSram(sramPath().toStdString());

    const double inRate = m_host.avInfo().timing.sample_rate;
    m_audioInRate = inRate > 0 ? inRate : 48000.0;
    m_audio.setInputRate(m_audioInRate);

    m_diskCount = int(m_host.diskCount());
    m_diskIndex = int(m_host.diskIndex());

    m_playAccumMs = 0;
    m_playMinutes = 0;
    m_playClock.start();
    m_minuteTimer.start();

    // Not: çekirdek yüklendiği iş parçacığından farklı bir iş parçacığında
    // çalıştırılıyor. Yazılım çekirdekleri için sorun değil; GPU çekirdekleri
    // (SET_HW_RENDER) için yükleme de emülasyon iş parçacığına taşınmalı.
    m_running = true;
    m_thread.reset(QThread::create([this] { loop(); }));
    m_thread->setObjectName("konsolos-emu");
    m_thread->start(QThread::HighPriority);
    emit slotsChanged();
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
        processCommands();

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

    // Kapanışta kuyrukta kalan komutları da çalıştır; runOnEmuThread sonsuza kadar beklemesin.
    processCommands();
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
}

void Session::resume()
{
    if (!m_paused) return;
    m_paused = false;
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

QString Session::safeName(const QString &name)
{
    QString out = name;
    for (qsizetype i = 0; i < out.size(); ++i) {
        const QChar ch = out.at(i);
        if (ch == QLatin1Char('/') || ch == QLatin1Char('\\')
            || ch == QLatin1Char(':') || ch.category() == QChar::Other_Control)
            out[i] = QLatin1Char('_');
    }
    return out.isEmpty() ? QStringLiteral("oyun") : out;
}

QString Session::sramPath() const
{
    const QString title = m_safeTitle.isEmpty() ? QStringLiteral("oyunsuz") : m_safeTitle;
    return m_dataDir + "/saves/" + title + ".srm";
}

QString Session::slotBase(int slot) const
{
    const QString title = m_safeTitle.isEmpty() ? QStringLiteral("oyunsuz") : m_safeTitle;
    const QString name = slot == 0 ? QStringLiteral("auto")
                                   : QStringLiteral("slot%1").arg(slot);
    return m_dataDir + "/states/" + title + "/" + name;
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
        haveFrame = m_host.video().copyLatest(frame);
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
    const bool ran = runOnEmuThread([&] { have = m_host.video().copyLatest(frame); });
    if (!ran || !have || frame.width == 0 || frame.height == 0)
        return false;

    const qsizetype stride = qsizetype(frame.width) * 4;
    if (frame.pixels.size() < size_t(stride) * size_t(frame.height))
        return false;

    const QImage view(reinterpret_cast<const uchar *>(frame.pixels.data()),
                      int(frame.width), int(frame.height), stride, QImage::Format_RGB32);
    const QImage shot = view.copy();   // çekirdek arabelleğinden derin kopya
    if (shot.isNull())
        return false;

    const QString dir = m_dataDir + "/screenshots";
    if (!QDir().mkpath(dir))
        return false;

    const QString title = m_safeTitle.isEmpty() ? QStringLiteral("oyunsuz") : m_safeTitle;
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString path = dir + "/" + title + "-" + stamp + ".png";

    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !shot.save(&buffer, "PNG")) {
        std::fprintf(stderr, "konsolos-retro: ekran görüntüsü kodlanamadı\n");
        return false;
    }
    buffer.close();

    std::string err;
    if (!writeAtomic(path, png, &err)) {
        std::fprintf(stderr, "konsolos-retro: ekran görüntüsü yazılamadı (%s): %s\n",
                     path.toStdString().c_str(), err.c_str());
        return false;
    }
    return true;
}

int Session::loadState(int slot)
{
    return loadState(slot, false);
}

int Session::loadState(int slot, bool force)
{
    const QString base = slotBase(slot);
    if (!QFileInfo(base + ".state").exists())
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
    QVariantList out;
    for (int slot = 1; slot <= 3; ++slot) {
        const QString base = slotBase(slot);
        const QFileInfo stateInfo(base + ".state");
        const QJsonObject meta = readJson(base + ".json");

        QVariantMap item;
        item.insert("slot", slot);
        item.insert("exists", stateInfo.exists());

        const QDateTime stamp = QDateTime::fromString(meta.value("time").toString(), Qt::ISODate);
        item.insert("time", stamp.isValid() ? stamp.toLocalTime() : QDateTime());

        const QFileInfo pngInfo(base + ".png");
        if (pngInfo.exists()) {
            QUrl url = QUrl::fromLocalFile(base + ".png");
            url.setQuery(QStringLiteral("v=%1").arg(pngInfo.lastModified().toMSecsSinceEpoch()));
            item.insert("thumbnail", url);
        } else {
            item.insert("thumbnail", QUrl());
        }

        const bool mismatch = meta.contains("coreVersion")
                           && meta.value("coreVersion").toString() != version;
        item.insert("versionMismatch", mismatch);
        out.append(item);
    }
    return out;
}

bool Session::hasAutoState() const
{
    return QFileInfo(slotBase(0) + ".state").exists();
}

bool Session::stateSupported() const
{
    return m_host.stateSupported();
}

void Session::flushSram()
{
    // Battery-critical path; device battery reading is an unverified assumption.
    runOnEmuThread([this] { m_host.writeSram(sramPath().toStdString()); });
}

void Session::saveAndQuit()
{
    pause();
    saveState(0);
    flushSram();
    emit quitRequested();
}

bool Session::loadInputMap(const QString &jsonPath)
{
    QFile f(jsonPath);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject keys = QJsonDocument::fromJson(f.readAll()).object().value("keys").toObject();

    std::unordered_map<uint32_t, unsigned> map;
    std::unordered_map<uint32_t, QString> names;
    m_mappedKeys.clear();
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        const std::string name = it.key().toStdString();
        const std::string button = it.value().toString().toStdString();
        uint32_t code = 0;
        unsigned id = 0;
        if (!konsolos::evdevCodeFromName(name, &code)
            || !konsolos::retroButtonFromName(button, &id)) {
            std::fprintf(stderr, "konsolos-retro: input.json: bilinmeyen tuş \"%s\"\n",
                         !konsolos::evdevCodeFromName(name, &code) ? name.c_str() : button.c_str());
            continue;
        }
        map[code] = id;
        m_mappedKeys.insert(code);
        const QString label = konsolosButtonName(id);
        if (!label.isEmpty())
            names[code] = label;
    }
    m_keyButtons = std::move(names);
    m_input.setMap(std::move(map));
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
