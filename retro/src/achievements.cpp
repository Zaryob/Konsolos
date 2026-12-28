#include "achievements.h"

#include "core_host.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QPointer>
#include <QSaveFile>

#include <algorithm>
#include <cstdio>
#include <cstring>

#ifdef KONSOLOS_HAVE_RCHEEVOS

#include "game_hash.h"

#include <rcheevos/rc_client.h>
#include <rcheevos/rc_consoles.h>
#include <rcheevos/rc_error.h>

namespace konsolos {

namespace {

QString text(const char *key)
{
    return QCoreApplication::translate("Achievements", key);
}

// One for the program: an award that is on its way arrives even if the game is closed.
QNetworkAccessManager *network()
{
    static QPointer<QNetworkAccessManager> manager;
    if (!manager) {
        manager = new QNetworkAccessManager(QCoreApplication::instance());
        manager->setTransferTimeout(20000);
    }
    return manager;
}

QString errorText(int result, const char *message)
{
    switch (result) {
    case RC_INVALID_CREDENTIALS: return text(QT_TRANSLATE_NOOP("Achievements", "Kullanıcı adı ya da parola yanlış"));
    case RC_EXPIRED_TOKEN:
    case RC_ACCESS_DENIED: return text(QT_TRANSLATE_NOOP("Achievements", "Oturumun süresi doldu, yeniden girin"));
    case RC_NO_RESPONSE:
    case RC_API_FAILURE:
        if (!message || !*message)
            return text(QT_TRANSLATE_NOOP("Achievements", "retroachievements.org'a ulaşılamadı"));
        break;
    default: break;
    }
    return QString::fromUtf8(message ? message : rc_error_str(result));
}

} // namespace

bool Achievements::available(const QString &system)
{
    return achievementConsole(system.toStdString()) != 0;
}

Achievements::Achievements(CoreHost &host, std::function<void(std::function<void()>)> toEmulation, Listener listener)
    : m_host(host), m_toEmulation(std::move(toEmulation)), m_listener(std::make_shared<Listener>(std::move(listener)))
{
}

Achievements::~Achievements()
{
    // stop() has been called: the emulation thread is gone. Late news finds nobody.
    *m_listener = {};
}

Achievements::State Achievements::state() const
{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_state;
}

void Achievements::update(const std::function<void(State &)> &change)
{
    {
        std::lock_guard<std::mutex> lock(m_lock);
        change(m_state);
    }
    tell([](const Listener &listener) { if (listener.changed) listener.changed(); });
}

void Achievements::tell(std::function<void(const Listener &)> what)
{
    QMetaObject::invokeMethod(QCoreApplication::instance(), [listener = m_listener, what = std::move(what)] {
        what(*listener);
    }, Qt::QueuedConnection);
}

// ---------- Interface thread ----------

void Achievements::start(const QString &system, const QString &gamePath, const QString &accountFile)
{
    m_accountFile = accountFile;
    const uint32_t console = achievementConsole(system.toStdString());
    if (console == 0 || gamePath.isEmpty())
        return;
    m_toEmulation([this, console, path = gamePath.toStdString()] {
        m_console = console;
        m_gamePath = path;
    });

    QFile file(accountFile);
    if (!file.open(QIODevice::ReadOnly))
        return;   // nobody has signed in: nothing goes over the network
    const QJsonObject account = QJsonDocument::fromJson(file.readAll()).object();
    const QByteArray user = account.value(QLatin1String("user")).toString().toUtf8();
    const QByteArray token = account.value(QLatin1String("token")).toString().toUtf8();
    if (user.isEmpty() || token.isEmpty())
        return;
    update([&](State &state) { state.status = SigningIn; state.user = QString::fromUtf8(user); });
    m_toEmulation([this, user, token] {
        create();
        rc_client_begin_login_with_token(m_client, user.constData(), token.constData(), &Achievements::onSignedIn, this);
        beginLoad();   // waits by itself until signing in is done
    });
}

void Achievements::signIn(const QString &user, const QString &password)
{
    update([](State &state) { state.status = SigningIn; state.message.clear(); });
    m_toEmulation([this, user = user.trimmed().toUtf8(), password = password.toUtf8()] {
        create();
        rc_client_begin_login_with_password(m_client, user.constData(), password.constData(),
                                            &Achievements::onSignedIn, this);
        if (!m_loaded)
            beginLoad();
    });
}

void Achievements::signOut()
{
    QFile::remove(m_accountFile);
    m_toEmulation([this] {
        if (m_client)
            rc_client_logout(m_client);   // forgets the game too
        m_loaded = false;
    });
    update([](State &state) { state = State(); });
}

void Achievements::saveAccount(const QString &user, const QString &token)
{
    QDir().mkpath(QFileInfo(m_accountFile).path());
    QSaveFile file(m_accountFile);
    const QJsonObject account{{QStringLiteral("user"), user}, {QStringLiteral("token"), token}};
    if (!file.open(QIODevice::WriteOnly)
        || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)   // before anything is in it
        || file.write(QJsonDocument(account).toJson()) < 0 || !file.commit())
        std::fprintf(stderr, "konsolos-retro: could not write %s\n", qPrintable(m_accountFile));
}

// ---------- Emulation thread ----------

void Achievements::create()
{
    if (m_client)
        return;
    m_client = rc_client_create(&Achievements::readMemory, &Achievements::serverCall);
    rc_client_set_userdata(m_client, this);
    rc_client_set_hardcore_enabled(m_client, 0);
    rc_client_set_event_handler(m_client, &Achievements::onEvent);
    if (const QByteArray host = qgetenv("KONSOLOS_ACHIEVEMENTS_HOST"); !host.isEmpty())
        rc_client_set_host(m_client, host.constData());   // for tests
}

void Achievements::beginLoad()
{
    const std::string hash = achievementHash(m_console, m_gamePath);
    if (hash.empty()) {
        update([](State &state) { state.status = NoGame; });
        return;
    }
    rc_client_begin_load_game(m_client, hash.c_str(), &Achievements::onLoaded, this);
}

void Achievements::onSignedIn(int result, const char *message, rc_client_t *client, void *data)
{
    auto *self = static_cast<Achievements *>(data);
    if (self->m_stopping)
        return;
    if (result == RC_OK) {
        const rc_client_user_t *user = rc_client_get_user_info(client);
        const QString name = QString::fromUtf8(user->display_name);
        const QString account = QString::fromUtf8(user->username);
        const QString token = QString::fromUtf8(user->token);
        self->update([&](State &state) {
            state.user = name;
            state.message.clear();
            if (state.status == SigningIn)
                state.status = Loading;
        });
        // In the interface thread, where signing out removes the file.
        self->tell([self, account, token](const Listener &listener) {
            if (listener.changed)
                self->saveAccount(account, token);
        });
        return;
    }
    const bool refused = result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN || result == RC_ACCESS_DENIED;
    const QString why = errorText(result, message);
    self->update([&](State &state) {
        // Without a network whoever has signed in before stays signed in.
        state.status = refused || state.user.isEmpty() ? SignedOut : Offline;
        state.message = why;
    });
}

void Achievements::onLoaded(int result, const char *message, rc_client_t *client, void *data)
{
    auto *self = static_cast<Achievements *>(data);
    if (self->m_stopping)
        return;
    if (result != RC_OK) {
        if (result == RC_LOGIN_REQUIRED || result == RC_ABORTED)
            return;   // onSignedIn has said why
        const bool unknown = result == RC_NO_GAME_LOADED;
        if (!unknown)
            std::fprintf(stderr, "konsolos-retro: achievements: %s\n", message && *message ? message : rc_error_str(result));
        self->update([&](State &state) { state.status = unknown ? NoGame : Offline; });
        return;
    }
    self->m_loaded = true;
    self->collect();
    const State now = self->state();
    if (now.status == Ready) {
        const QString line = text(QT_TRANSLATE_NOOP("Achievements", "Başarımlar: %1/%2")).arg(now.unlocked).arg(now.list.size());
        self->tell([line](const Listener &listener) { if (listener.notice) listener.notice(line); });
    }
    Q_UNUSED(client);
}

void Achievements::collect()
{
    QList<Achievement> list;
    int unlocked = 0;
    rc_client_achievement_list_t *all = rc_client_create_achievement_list(
        m_client, RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE, RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
    for (uint32_t b = 0; b < all->num_buckets; ++b) {
        const rc_client_achievement_bucket_t &bucket = all->buckets[b];
        if (bucket.bucket_type == RC_CLIENT_ACHIEVEMENT_BUCKET_UNSUPPORTED)
            continue;
        for (uint32_t i = 0; i < bucket.num_achievements; ++i) {
            const rc_client_achievement_t *from = bucket.achievements[i];
            Achievement a;
            a.title = QString::fromUtf8(from->title);
            a.description = QString::fromUtf8(from->description);
            a.points = int(from->points);
            a.unlocked = from->unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE;
            if (!a.unlocked)
                a.progress = QString::fromUtf8(from->measured_progress);
            char url[256] = {};
            if (rc_client_achievement_get_image_url(from, a.unlocked ? RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED
                                                                     : RC_CLIENT_ACHIEVEMENT_STATE_ACTIVE,
                                                    url, sizeof url) == RC_OK)
                a.badge = QString::fromUtf8(url);
            unlocked += a.unlocked;
            list.append(a);
        }
    }
    rc_client_destroy_achievement_list(all);
    // What can still be earned first.
    std::stable_sort(list.begin(), list.end(), [](const Achievement &a, const Achievement &b) {
        return !a.unlocked && b.unlocked;
    });

    rc_client_user_game_summary_t summary{};
    rc_client_get_user_game_summary(m_client, &summary);
    const rc_client_game_t *game = rc_client_get_game_info(m_client);
    const QString title = game ? QString::fromUtf8(game->title) : QString();
    update([&](State &state) {
        state.status = list.isEmpty() ? NoGame : Ready;
        state.game = title;
        state.list = list;
        state.unlocked = unlocked;
        state.points = int(summary.points_core);
        state.pointsUnlocked = int(summary.points_unlocked);
    });
}

void Achievements::onEvent(const rc_client_event_t *event, rc_client_t *client)
{
    auto *self = static_cast<Achievements *>(rc_client_get_userdata(client));
    switch (event->type) {
    case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED: {
        Achievement a;
        a.title = QString::fromUtf8(event->achievement->title);
        a.description = QString::fromUtf8(event->achievement->description);
        a.points = int(event->achievement->points);
        a.unlocked = true;
        char url[256] = {};
        if (rc_client_achievement_get_image_url(event->achievement, RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED, url, sizeof url) == RC_OK)
            a.badge = QString::fromUtf8(url);
        self->tell([a](const Listener &listener) { if (listener.earned) listener.earned(a); });
        self->collect();
        break;
    }
    case RC_CLIENT_EVENT_GAME_COMPLETED:
        self->tell([](const Listener &listener) {
            if (listener.notice)
                listener.notice(text(QT_TRANSLATE_NOOP("Achievements", "Bu oyunun bütün başarımları tamam")));
        });
        break;
    case RC_CLIENT_EVENT_DISCONNECTED:
        self->tell([](const Listener &listener) {
            if (listener.notice)
                listener.notice(text(QT_TRANSLATE_NOOP("Achievements", "Ağ yok: başarım bağlantı gelince gönderilecek")));
        });
        break;
    case RC_CLIENT_EVENT_SERVER_ERROR:
        std::fprintf(stderr, "konsolos-retro: achievements: %s: %s\n", event->server_error->api,
                     event->server_error->error_message);
        break;
    default:
        break;
    }
}

void Achievements::frame()
{
    if (m_loaded)
        rc_client_do_frame(m_client);
}

void Achievements::idle()
{
    if (m_client)
        rc_client_idle(m_client);
}

void Achievements::jumped()
{
    if (m_loaded)
        rc_client_reset(m_client);
}

void Achievements::stop()
{
    m_loaded = false;
    m_stopping = true;
    if (!m_client)
        return;
    // Each request gets its answer, so that the library frees what it kept for it. One that
    // awards something goes on without us.
    const std::map<int, Pending> pending = std::move(m_pending);
    m_pending.clear();
    rc_api_server_response_t none{};
    none.body = "closed";
    none.body_length = 6;
    none.http_status_code = RC_API_SERVER_RESPONSE_CLIENT_ERROR;
    for (const auto &[id, request] : pending)
        request.callback(&none, request.data);
    rc_client_destroy(m_client);
    m_client = nullptr;
}

// ---------- The network ----------

void Achievements::serverCall(const rc_api_request_t *request,
                              void (*callback)(const rc_api_server_response_t *, void *), void *data,
                              rc_client_t *client)
{
    auto *self = static_cast<Achievements *>(rc_client_get_userdata(client));
    const int id = ++self->m_lastId;
    self->m_pending[id] = {callback, data};

    QNetworkRequest out(QUrl(QString::fromUtf8(request->url)));
    char clause[64] = {};
    rc_client_get_user_agent_clause(client, clause, sizeof clause);
    out.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Konsolos/" KONSOLOS_VERSION " ") + QString::fromUtf8(clause));
    const QByteArray body(request->post_data ? request->post_data : "");
    if (request->post_data)
        out.setHeader(QNetworkRequest::ContentTypeHeader,
                      QByteArray(request->content_type ? request->content_type : "application/x-www-form-urlencoded"));

    self->tell([self, id, out, body](const Listener &listener) {
        if (!listener.changed)
            return;
        QNetworkReply *reply = body.isEmpty() ? network()->get(out) : network()->post(out, body);
        QObject::connect(reply, &QNetworkReply::finished, reply, [self, id, reply, listener = self->m_listener] {
            reply->deleteLater();
            if (!listener->changed)
                return;   // the game is closed
            const QVariant status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
            const int code = status.isValid() ? status.toInt() : int(RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR);
            const QByteArray answer = status.isValid() ? reply->readAll() : QByteArray();
            self->m_toEmulation([self, id, code, answer] { self->answered(id, code, answer); });
        });
    });
}

void Achievements::answered(int id, int status, const QByteArray &body)
{
    const auto it = m_pending.find(id);
    if (it == m_pending.end())
        return;
    const Pending request = it->second;
    m_pending.erase(it);
    rc_api_server_response_t response{};
    response.body = body.constData();
    response.body_length = size_t(body.size());
    response.http_status_code = status;
    request.callback(&response, request.data);
}

// ---------- The memory of the console ----------

// The site numbers the memory of a console in its own way. Where each part of it is, the core
// says either with a map of its address space or by handing out its memory as a whole.
void Achievements::mapMemory()
{
    m_blocks.clear();
    const rc_memory_regions_t *regions = rc_console_memory_regions(m_console);
    if (!regions)
        return;
    const auto add = [this](uint32_t start, uint32_t size, const uint8_t *data) {
        if (!m_blocks.empty()) {
            Block &last = m_blocks.back();
            if (last.start + last.size == start && last.data + last.size == data) {
                last.size += size;
                return;
            }
        }
        m_blocks.push_back({start, size, data});
    };

    for (uint32_t i = 0; i < regions->num_regions; ++i) {
        const rc_memory_region_t &region = regions->region[i];
        if (region.type == RC_MEMORY_TYPE_UNUSED)
            continue;
        const uint32_t size = region.end_address - region.start_address + 1;
        if (m_host.hasMemoryMap()) {
            for (uint32_t done = 0; done < size;) {
                size_t run = 0;
                const uint8_t *data = m_host.mappedMemory(size_t(region.real_address) + done, &run);
                run = std::min<size_t>(std::max<size_t>(run, 1), size - done);
                if (data)
                    add(region.start_address + done, uint32_t(run), data);
                done += uint32_t(run);
            }
            continue;
        }
        const unsigned kind = region.type == RC_MEMORY_TYPE_SAVE_RAM ? RETRO_MEMORY_SAVE_RAM
                            : region.type == RC_MEMORY_TYPE_VIDEO_RAM ? RETRO_MEMORY_VIDEO_RAM
                            : region.type == RC_MEMORY_TYPE_SYSTEM_RAM ? RETRO_MEMORY_SYSTEM_RAM : ~0u;
        if (kind == ~0u)
            continue;
        uint32_t first = region.start_address;
        for (uint32_t k = 0; k < i; ++k) {
            if (regions->region[k].type == region.type)
                first = std::min(first, regions->region[k].start_address);
        }
        size_t have = 0;
        const uint8_t *data = m_host.memoryPointer(kind, &have);
        const size_t offset = region.start_address - first;
        if (data && offset < have)
            add(region.start_address, uint32_t(std::min<size_t>(size, have - offset)), data + offset);
    }
}

uint32_t Achievements::readMemory(uint32_t address, uint8_t *buffer, uint32_t bytes, rc_client_t *client)
{
    auto *self = static_cast<Achievements *>(rc_client_get_userdata(client));
    // The library tries every address while it loads the achievements, and drops those that it
    // cannot read; by then the core has been running for a while.
    if (self->m_blocks.empty())
        self->mapMemory();
    uint32_t done = 0;
    while (done < bytes) {
        const uint32_t at = address + done;
        auto it = std::upper_bound(self->m_blocks.begin(), self->m_blocks.end(), at,
                                   [](uint32_t value, const Block &block) { return value < block.start; });
        if (it == self->m_blocks.begin())
            break;
        --it;
        if (at - it->start >= it->size)
            break;
        const uint32_t part = std::min(bytes - done, it->size - (at - it->start));
        std::memcpy(buffer + done, it->data + (at - it->start), part);
        done += part;
    }
    return done;
}

} // namespace konsolos

#else // no librcheevos

namespace konsolos {

bool Achievements::available(const QString &) { return false; }
Achievements::Achievements(CoreHost &host, std::function<void(std::function<void()>)>, Listener) : m_host(host) {}
Achievements::~Achievements() = default;
Achievements::State Achievements::state() const { return m_state; }
void Achievements::start(const QString &, const QString &, const QString &) {}
void Achievements::signIn(const QString &, const QString &) {}
void Achievements::signOut() {}
void Achievements::frame() {}
void Achievements::idle() {}
void Achievements::jumped() {}
void Achievements::stop() {}

} // namespace konsolos

#endif
