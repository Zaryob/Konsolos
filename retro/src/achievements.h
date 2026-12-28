// RetroAchievements: signs in, finds the game, watches the memory of the console and tells
// the site what was earned. Everything of the library happens in the emulation thread; this
// class carries requests and news between it and the interface.
//
// Only the "softcore" kind: states, rewinding and cheat codes are part of this console, and
// the site accepts "hardcore" only from programs it has checked.
#pragma once

#include <QList>
#include <QNetworkAccessManager>
#include <QString>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

struct rc_client_t;
struct rc_client_event_t;
struct rc_api_request_t;
struct rc_api_server_response_t;

namespace konsolos {

class CoreHost;

struct Achievement {
    QString title, description;
    QString progress;            // "12/40", empty if it is not counted
    QString badge;               // address of the picture
    int points = 0;
    bool unlocked = false;
};

class Achievements {
public:
    enum Status {
        SignedOut,
        SigningIn,
        Loading,
        Ready,
        NoGame,        // the site does not know this file, or has no achievements for it
        Offline,
    };

    struct State {
        Status status = SignedOut;
        QString user;
        QString message;         // why signing in failed
        QString game;
        QList<Achievement> list;
        int unlocked = 0, points = 0, pointsUnlocked = 0;
    };

    // Told in the interface thread.
    struct Listener {
        std::function<void()> changed;
        std::function<void(const Achievement &)> earned;
        std::function<void(const QString &)> notice;
    };

    // `toEmulation` hands over work without waiting for it.
    Achievements(CoreHost &host, std::function<void(std::function<void()>)> toEmulation, Listener listener);
    ~Achievements();

    // Whether this build can do it at all, and for which systems.
    static bool available(const QString &system);

    // Interface thread
    void start(const QString &system, const QString &gamePath, const QString &accountFile);
    void signIn(const QString &user, const QString &password);
    void signOut();
    State state() const;

    // Emulation thread
    void frame();
    void idle();
    void jumped();               // a state was loaded: what was counted no longer holds
    void stop();                 // before the core goes

private:
    struct Block {
        uint32_t start = 0, size = 0;
        const uint8_t *data = nullptr;
    };
    struct Pending {
        void (*callback)(const rc_api_server_response_t *, void *) = nullptr;
        void *data = nullptr;
    };

    static uint32_t readMemory(uint32_t address, uint8_t *buffer, uint32_t bytes, rc_client_t *client);
    static void serverCall(const rc_api_request_t *request,
                           void (*callback)(const rc_api_server_response_t *, void *), void *data,
                           rc_client_t *client);
    static void onEvent(const rc_client_event_t *event, rc_client_t *client);
    static void onSignedIn(int result, const char *message, rc_client_t *client, void *self);
    static void onLoaded(int result, const char *message, rc_client_t *client, void *self);

    void create();
    void beginLoad();
    void mapMemory();
    void answered(int id, int status, const QByteArray &body);
    void collect();              // the list as it is now, for the interface
    void update(const std::function<void(State &)> &change);
    void tell(std::function<void(const Listener &)> what);
    void saveAccount(const QString &user, const QString &token);

    CoreHost &m_host;
    std::function<void(std::function<void()>)> m_toEmulation;
    // Shared with work that is on its way to the interface thread and may arrive after the end.
    std::shared_ptr<Listener> m_listener;

    // Interface thread
    QString m_accountFile;

    // Emulation thread
    rc_client_t *m_client = nullptr;
    uint32_t m_console = 0;
    std::string m_gamePath;
    std::vector<Block> m_blocks;
    std::map<int, Pending> m_pending;
    int m_lastId = 0;
    bool m_loaded = false;
    bool m_stopping = false;

    mutable std::mutex m_lock;
    State m_state;
};

} // namespace konsolos
