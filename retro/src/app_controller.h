// Application flow: switching between the library and game sessions in the same process.
#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QString>
#include <QTimer>
#include <QVariantMap>
#include <cstdint>
#include <memory>

#include "emulator_manager.h"
#include "game_library.h"
#include "gamepads.h"
#include "session.h"

class AudioOutput;
class QKeyEvent;

class AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(GameLibrary *library READ library CONSTANT)
    Q_PROPERTY(EmulatorManager *emulators READ emulators CONSTANT)
    Q_PROPERTY(Session *session READ session NOTIFY sessionChanged)
    Q_PROPERTY(bool libraryMode READ libraryMode CONSTANT)
    Q_PROPERTY(QVariantMap currentGame READ currentGame NOTIFY sessionChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
public:
    explicit AppController(bool libraryMode, QObject *parent = nullptr);
    ~AppController() override;

    GameLibrary *library() { return &m_library; }
    EmulatorManager *emulators() { return &m_emulators; }
    Session *session() const { return m_session.get(); }
    bool libraryMode() const { return m_libraryMode; }
    QVariantMap currentGame() const { return m_currentGame; }
    QString lastError() const { return m_lastError; }

    void setWindow(QQuickWindow *window) { m_window = window; }
    // Direct mode: konsolos-retro <core.so> [game]
    bool startDirect(const QString &corePath, const QString &romPath, QString *error);

    // Starts a game from the library; game is GameLibrary's map for it.
    Q_INVOKABLE bool play(const QVariantMap &game, bool resumeAuto = false);
    Q_INVOKABLE void quitToShell();
    Q_INVOKABLE QString buttonForKey(int nativeScanCode) const;

    QString inputMapPath() const;

    // Window keys: go to the session if there is one, otherwise to the QML screens.
    bool handleKey(QKeyEvent *ev);
    void focusLost();

    // Looks for controllers from now on.
    void startGamepads() { m_pads.start(); }
    Gamepads *gamepads() { return &m_pads; }

signals:
    void notice(const QString &text);   // a line that goes away by itself
    void sessionChanged();
    void lastErrorChanged();
    void debugOpenGames(const QString &systemId);   // development: open the game list
    void debugOpenEmulators();                      // development: open the emulator list

private:
    bool startSession(const QString &corePath, const QString &romPath,
                      const QString &systemId, QString *error);
    void onQuitRequested();
    void teardownSession();
    void loadButtonMap();
    void setLastError(const QString &message);

    // A controller: to the game, or to the screens as if it were the keys of the device.
    bool hasFocus() const;
    void padButton(int player, unsigned id, bool down);
    void padAxis(int player, unsigned index, unsigned id, qint16 value);
    void padArrow(unsigned id, bool down);
    void sendKey(const QString &button, bool down, bool repeat = false);

    GameLibrary m_library;
    EmulatorManager m_emulators;
    std::unique_ptr<Session> m_session;
    std::unique_ptr<AudioOutput> m_audio;   // destroyed before the session
    QPointer<QQuickWindow> m_window;
    bool m_libraryMode = false;
    bool m_closing = false;
    QVariantMap m_currentGame;
    QString m_currentRelPath;
    QString m_lastError;
    QHash<uint32_t, QString> m_keyButtons;  // scan code -> button name

    Gamepads m_pads;
    bool m_sending = false;          // the key on its way to the screens comes from a controller
    QTimer m_padRepeat;              // an arrow that is held goes on
    unsigned m_padArrow = 0;
    int m_stickX = 0, m_stickY = 0;  // -1, 0, 1: where the left stick points in a menu
};
