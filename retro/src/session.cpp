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

#include <cmath>
#include <fstream>
#include <thread>

// libretro tuş adları (input.json'daki değerler)
static const QHash<QString, unsigned> kRetroIds = {
    {"UP", RETRO_DEVICE_ID_JOYPAD_UP},       {"DOWN", RETRO_DEVICE_ID_JOYPAD_DOWN},
    {"LEFT", RETRO_DEVICE_ID_JOYPAD_LEFT},   {"RIGHT", RETRO_DEVICE_ID_JOYPAD_RIGHT},
    {"A", RETRO_DEVICE_ID_JOYPAD_A},         {"B", RETRO_DEVICE_ID_JOYPAD_B},
    {"X", RETRO_DEVICE_ID_JOYPAD_X},         {"Y", RETRO_DEVICE_ID_JOYPAD_Y},
    {"L", RETRO_DEVICE_ID_JOYPAD_L},         {"R", RETRO_DEVICE_ID_JOYPAD_R},
    {"START", RETRO_DEVICE_ID_JOYPAD_START}, {"SELECT", RETRO_DEVICE_ID_JOYPAD_SELECT},
};

Session::Session(QObject *parent) : QObject(parent)
{
    m_dataDir = QDir::homePath() + "/.local/share/pt35/retro";
    for (const char *d : {"system", "saves", "states", "screenshots"})
        QDir().mkpath(m_dataDir + "/" + d);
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

    // Not: çekirdek yüklendiği iş parçacığından farklı bir iş parçacığında
    // çalıştırılıyor. Yazılım çekirdekleri için sorun değil; GPU çekirdekleri
    // (SET_HW_RENDER) için yükleme de emülasyon iş parçacığına taşınmalı.
    m_running = true;
    m_thread.reset(QThread::create([this] { loop(); }));
    m_thread->setObjectName("pt35-emu");
    m_thread->start(QThread::HighPriority);
    return true;
}

void Session::loop()
{
    using clock = std::chrono::steady_clock;
    const double fps = m_host.avInfo().timing.fps > 0 ? m_host.avInfo().timing.fps : 60.0;
    const auto frame = std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(1.0 / fps));
    auto next = clock::now();
    QElapsedTimer sramTimer;
    sramTimer.start();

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

        // MVP: sabit saatle zamanlama. Hedef yapı: görüntü dikey eşitlemeye kilitli,
        // ses dinamik oran kontrolüyle uydurulur (mimari dokümanı, Ses ve senkron).
        if (sramTimer.elapsed() > 30000) {
            m_host.writeSram(sramPath().toStdString());
            sramTimer.restart();
        }
        next += frame;
        std::this_thread::sleep_until(next);
    }
}

void Session::pause()
{
    if (m_paused) return;
    m_pauseRequested = true;
    while (!m_idle && m_running)  // iş parçacığının kare ortasında olmadığından emin ol
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    m_paused = true;
    emit pausedChanged();
}

void Session::resume()
{
    if (!m_paused) return;
    m_paused = false;
    m_pauseRequested = false;
    emit pausedChanged();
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
    m_keyMap.clear();
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        bool ok = false;
        quint32 code = it.key().toUInt(&ok);
        if (ok && kRetroIds.contains(it.value().toString()))
            m_keyMap.insert(code, kRetroIds.value(it.value().toString()));
    }
    return !m_keyMap.isEmpty();
}

bool Session::handleKey(QKeyEvent *ev)
{
    if (ev->isAutoRepeat())
        return true;
    // Wayland ve X11'de Qt'nin nativeScanCode'u XKB kodu (evdev + 8).
    // EGLFS'te giriş eklentisine göre değişebilir: cihazda evtest ile karşılaştırılmalı,
    // gerekirse PT35_SCANCODE_OFFSET ile ezilir.
    static const int offset = qEnvironmentVariableIsSet("PT35_SCANCODE_OFFSET")
        ? qEnvironmentVariableIntValue("PT35_SCANCODE_OFFSET")
        : (QGuiApplication::platformName() == QLatin1String("wayland")
           || QGuiApplication::platformName() == QLatin1String("xcb")) ? 8 : 0;
    const quint32 code = ev->nativeScanCode() - quint32(offset);
    auto it = m_keyMap.constFind(code);
    if (it == m_keyMap.constEnd())
        return false;
    const bool down = ev->type() == QEvent::KeyPress;
    if (*it == RETRO_DEVICE_ID_JOYPAD_SELECT) m_selectDown = down;
    if (*it == RETRO_DEVICE_ID_JOYPAD_START) m_startDown = down;
    if (down && m_selectDown && m_startDown) {
        m_host.setButton(RETRO_DEVICE_ID_JOYPAD_SELECT, false);
        m_host.setButton(RETRO_DEVICE_ID_JOYPAD_START, false);
        m_paused ? resume() : pause();
        return true;
    }
    if (m_paused)
        return false;  // menü açıkken tuşlar QML'e gider
    // TODO: tek başına SELECT/START için 60 ms bekleme (dokümandaki "Menü tuşu")
    m_host.setButton(*it, down);
    return true;
}
