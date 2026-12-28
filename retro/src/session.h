// A game session: runs the core in its own thread and offers the menu's actions
// to QML (resume, save, load, fast forward).
#pragma once

#include <string>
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

#include "achievements.h"
#include "audio_pipeline.h"
#include "cheat_list.h"
#include "core_host.h"
#include "hw_render.h"
#include "input_mapper.h"
#include "key_layout.h"
#include "rewind_buffer.h"

class QKeyEvent;
// On Wayland/X11 Qt's nativeScanCode is the XKB code (evdev + 8), on EGLFS the offset is 0.
// KONSOLOS_SCANCODE_OFFSET overrides it. Session and AppController use the same offset.
int konsolosScancodeOffset();

// The menu name of a libretro button id ("A", "UP", ...); empty if unknown.
QString konsolosButtonName(unsigned id);

class Session : public QObject, public konsolos::InputMapper::Sink {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Session is created in C++")
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(int fastForward READ fastForward WRITE setFastForward NOTIFY fastForwardChanged)
    Q_PROPERTY(QString gameTitle READ gameTitle CONSTANT)
    Q_PROPERTY(QVariantList saveSlots READ saveSlots NOTIFY slotsChanged)
    Q_PROPERTY(bool hasAutoState READ hasAutoState NOTIFY slotsChanged)
    Q_PROPERTY(bool stateSupported READ stateSupported NOTIFY slotsChanged)
    Q_PROPERTY(int playMinutes READ playMinutes NOTIFY playMinutesChanged)
    Q_PROPERTY(int diskCount READ diskCount NOTIFY disksChanged)
    Q_PROPERTY(int diskIndex READ diskIndex NOTIFY disksChanged)
    // The system has an analogue stick, which the arrow keys can stand in for.
    Q_PROPERTY(bool hasStick READ hasStick NOTIFY keysChanged)
    // SELECT with ◀ rewinds, SELECT with ▶ is fast forward for as long as it is held.
    Q_PROPERTY(bool rewindEnabled READ rewindEnabled WRITE setRewindEnabled NOTIFY rewindChanged)
    Q_PROPERTY(bool rewindSupported READ rewindSupported NOTIFY rewindChanged)
    Q_PROPERTY(int activeCheats READ activeCheats NOTIFY cheatsChanged)
    // { available, status, user, message, game, unlocked, total, points, pointsUnlocked };
    // status: signedOut, signingIn, loading, ready, noGame, offline
    Q_PROPERTY(QVariantMap achievements READ achievements NOTIFY achievementsChanged)
    Q_PROPERTY(bool rewinding READ rewinding NOTIFY shortcutChanged)
    Q_PROPERTY(bool fastHeld READ fastHeld NOTIFY shortcutChanged)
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
    // The view keeps HwRender alive for as long as it holds frames.
    std::shared_ptr<konsolos::HwRender> hwRender() const { return m_hwRender; }

    // The scene graph's window (a shared context for GPU cores).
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

    bool hasStick() const { return m_hasStick; }

    QVariantMap achievements() const;
    // [{ title, description, progress, badge, points, unlocked }], first those still to be earned
    Q_INVOKABLE QVariantList achievementList() const;
    Q_INVOKABLE void signInToAchievements(const QString &user, const QString &password);
    Q_INVOKABLE void signOutOfAchievements();

    int activeCheats() const { return m_cheats.active(); }
    // [{ name, code, on }]
    Q_INVOKABLE QVariantList cheats() const;
    Q_INVOKABLE bool addCheat(const QString &name, const QString &code);
    Q_INVOKABLE void removeCheat(int index);
    Q_INVOKABLE void setCheat(int index, bool on);

    bool rewindEnabled() const { return m_rewindEnabled; }
    void setRewindEnabled(bool on);
    // False for cores that draw with the GPU and for those whose states take too long.
    bool rewindSupported() const { return m_rewindSupported; }
    bool rewinding() const { return m_rewindHeld; }
    bool fastHeld() const { return m_fastHeld; }

    // The keys of this game, or of every game of its system (KeyLayout).
    enum KeyScope { SystemKeys = konsolos::KeyLayout::System, GameKeys = konsolos::KeyLayout::Game };
    Q_ENUM(KeyScope)
    // [{ button, label, keys }]: the buttons the core says it has, except those that stay as they are.
    Q_INVOKABLE QVariantList keyRows(KeyScope scope) const;
    // { ok, key, otherKey, otherLabel }: otherKey now does what the key did before.
    Q_INVOKABLE QVariantMap assignKey(KeyScope scope, const QString &button, int nativeScanCode);
    Q_INVOKABLE void resetKeys(KeyScope scope);
    Q_INVOKABLE bool keysAreChanged(KeyScope scope) const { return m_layout.changed(layoutScope(scope)); }
    // "stick", "dir" or "both"
    Q_INVOKABLE QString arrowKeys(KeyScope scope) const { return m_layout.arrows(layoutScope(scope)); }
    Q_INVOKABLE void setArrowKeys(KeyScope scope, const QString &mode);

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

    // Keys from the window; SELECT+START opens the menu.
    bool handleKey(QKeyEvent *ev);
    bool loadInputMap(const QString &jsonPath);

    // The same for a controller; player 0 or 1. False: not for the game, the menu is open.
    bool padButton(int player, unsigned id, bool down);
    bool padAxis(int player, unsigned index, unsigned id, int16_t value);

    // For the menu's keys: the libretro button name, with the same scan code offset.
    Q_INVOKABLE QString buttonForKey(int nativeScanCode) const;

    // Focus is gone: release the pressed keys and pause the game.
    void focusLost();

signals:
    void pausedChanged();
    void fastForwardChanged();
    void quitRequested();
    void frameReady();      // from the emulation thread, over a queued connection
    void slotsChanged();
    void playMinutesChanged();
    void disksChanged();
    void keysChanged();
    void cheatsChanged();
    void achievementsChanged();
    void achievementEarned(const QVariantMap &achievement);
    void notice(const QString &text);
    void rewindChanged();
    void shortcutChanged();
    void rewindRefused();   // asked for, but not possible here
    void saveFailed(QString message);
    void screenshotSaved(QString path);
    void screenshotFailed(QString message);

private:
    // konsolos::InputMapper::Sink
    void setButton(unsigned id, bool down) override;
    void setAnalog(unsigned index, unsigned id, int16_t value) override;
    void toggleMenu() override;
    void shortcut(konsolos::InputMapper::Shortcut which, bool on) override;

    void emulationMain();        // emulation thread: load, run, close
    static QString loadErrorText(const std::string &error);
    bool loadSession(QString *error);   // loading stage (emulation thread)
    void runLoop();              // frame loop (emulation thread)
    void shutdownSession();      // remaining commands, SRAM, context, core
    void handBackContext();      // give the context back to the GUI thread

    void processCommands();      // emulation thread
    void keepForRewind(int framesRun, double frameMs);
    bool stepBack();             // false at the beginning of what was kept
    size_t drainHostAudio();     // collects all of the core's sound
    void reportAudioStats();     // 5-second window
    void updatePlayMinutes();    // emits a signal when the minute changes
    void refreshDisks();         // get the disc information from the emulation thread
    QString saveTitle() const;   // title for file names ("oyunsuz", no game, if empty)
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
    std::atomic<bool> m_idle{false};   // the thread is waiting in a pause
    std::atomic<bool> m_stateSupported{false};   // calculated by the emulation thread
    bool m_paused = false;
    bool m_exitFailed = false;         // the first attempt at "Save and exit" failed
    std::atomic<int> m_fastForward{1};

    // Rewinding. The buffer belongs to the emulation thread.
    static constexpr int kFastHeld = 3;              // times the normal speed
    std::atomic<bool> m_rewindEnabled{true};
    std::atomic<bool> m_rewindSupported{true};
    std::atomic<bool> m_rewindHeld{false};
    std::atomic<bool> m_fastHeld{false};
    konsolos::RewindBuffer m_rewind;
    std::vector<uint8_t> m_rewindState;
    int m_rewindEvery = 2;                           // frames between two states
    int m_rewindFrames = 0;
    int m_rewindSlow = 0;                            // states in a row that took too long
    double m_rewindCost = 0.0;                       // ms for one state, averaged
    QString m_title, m_safeTitle, m_romPath, m_dataDir;
    QString m_systemId;
    int m_diskCount = 0;
    int m_diskIndex = 0;

    // Loading handshake: start() waits until loading has finished.
    QString m_pendingCore, m_pendingRom;
    std::mutex m_loadMutex;
    std::condition_variable m_loadCv;
    bool m_loadDone = false;
    bool m_loadOk = false;
    QString m_loadError;

    // D-pad -> left stick
    static konsolos::KeyLayout::Scope layoutScope(KeyScope scope) { return konsolos::KeyLayout::Scope(scope); }
    void openKeys(const QString &game);
    void applyKeys();
    void applyCheats();
    void postToEmuThread(std::function<void()> fn);   // does not wait
    QString buttonLabel(const std::string &button) const;

    konsolos::KeyLayout m_layout;
    bool m_hasStick = false;
    konsolos::CheatList m_cheats;
    std::unique_ptr<konsolos::Achievements> m_achievements;
    bool m_wasRewinding = false;  // emulation thread
    bool m_arrowsStick = false;   // the arrow keys move the stick
    bool m_arrowsDir = true;      // the arrow keys are the arrows
    unsigned m_dpadDown = 0;
    bool m_fromPad = false;       // the button being sent is a controller's: its arrows are arrows
    uint16_t m_secondHeld = 0;    // what player 2 holds, for SELECT+START

    std::deque<std::function<void()>> m_commands;
    std::mutex m_cmdMutex;
    bool m_acceptCommands = false;     // guarded by m_cmdMutex: commands are refused once the loop has ended

    // Key mapping; touched only from the interface thread.
    konsolos::InputMapper m_input{*this};
    std::unordered_set<uint32_t> m_menuKeys;     // from input.json: the menu keeps these
    std::unordered_set<uint32_t> m_mappedKeys;
    std::unordered_map<uint32_t, QString> m_keyButtons;   // scan code -> button name
    QElapsedTimer m_clock;
    QTimer m_tickTimer;                // 10 ms, for waiting presses and releases

    // Time played, without pauses.
    QElapsedTimer m_playClock;
    qint64 m_playAccumMs = 0;
    int m_playMinutes = 0;
    QTimer m_minuteTimer;

    // Timing window; touched only by the emulation thread.
    uint64_t m_lateWakeups = 0;
    uint64_t m_skippedFrames = 0;
    double m_wakeMaxMs = 0.0;
};
