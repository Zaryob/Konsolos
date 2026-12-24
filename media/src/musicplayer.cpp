#include "musicplayer.h"

#include "filerelay.h"
#include "hlsrelay.h"
#include "mpdconnection.h"
#include "mpdprotocol.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <unistd.h>

namespace {

const QString kRadio = QStringLiteral("radio");
const QString kPodcast = QStringLiteral("podcast");

// MPD leaves the user name and password out of the addresses it reports.
QString comparable(const QString &address)
{
    if (!address.contains(QLatin1String("://")))
        return address;
    return QUrl(address).toString(QUrl::RemoveUserInfo | QUrl::FullyEncoded);
}

QString streamPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation)
           + QStringLiteral("/konsolos/stream.json");
}

} // namespace

MusicPlayer::MusicPlayer(QObject *parent)
    : QObject(parent)
    , m_cmd(new MpdConnection(this))
    , m_idle(new MpdConnection(this))
    , m_endpoint(defaultEndpoint())
{
    connect(m_cmd, &MpdConnection::ready, this, &MusicPlayer::onCommandReady);
    connect(m_cmd, &MpdConnection::closed, this, &MusicPlayer::onClosed);
    connect(m_idle, &MpdConnection::ready, this, &MusicPlayer::startIdle);
    connect(m_idle, &MpdConnection::closed, this, &MusicPlayer::onClosed);

    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &MusicPlayer::connectToServer);

    // A dropped connection is back at once; only a server that stays away is worth a message.
    m_lost.setSingleShot(true);
    m_lost.setInterval(1500);
    connect(&m_lost, &QTimer::timeout, this, [this] {
        m_connected = false;
        emit connectedChanged();
    });

    // MPD closes a connection that says nothing for a minute (connection_timeout).
    m_ping.setInterval(20000);
    connect(&m_ping, &QTimer::timeout, this, [this] { run(QStringLiteral("ping")); });

    // The elapsed time moves locally while playing; MPD does not push it.
    m_tick.setInterval(250);
    connect(&m_tick, &QTimer::timeout, this, &MusicPlayer::elapsedChanged);

    loadStream();
}

MusicPlayer::~MusicPlayer()
{
    if (kind() == kPodcast) {
        notePosition();
        saveStream();
    }
}

QString MusicPlayer::defaultEndpoint()
{
    const QByteArray env = qgetenv("MPD_HOST");
    if (!env.isEmpty())
        return QString::fromLocal8Bit(env);
    QString runtime = QString::fromLocal8Bit(qgetenv("XDG_RUNTIME_DIR"));
    if (runtime.isEmpty())
        runtime = QStringLiteral("/run/user/%1").arg(::getuid());
    // Same path as ListenStream in mpd.socket.
    return runtime + QStringLiteral("/mpd/socket");
}

QString MusicPlayer::configPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/mpd/mpd.conf");
}

QString MusicPlayer::fifoPath()
{
    return QDir::homePath() + QStringLiteral("/.local/state/mpd/fifo");
}

QByteArray MusicPlayer::defaultConfig(const QString &home, const QString &musicDir, const QString &fifo)
{
    QByteArray c;
    c += "# Written by Konsolos on first use; edit freely.\n";
    c += "music_directory    \"" + musicDir.toUtf8() + "\"\n";
    c += "playlist_directory \"" + home.toUtf8() + "/.local/share/mpd/playlists\"\n";
    c += "db_file            \"" + home.toUtf8() + "/.local/share/mpd/database\"\n";
    c += "state_file         \"" + home.toUtf8() + "/.local/state/mpd/state\"\n";
    c += "auto_update        \"yes\"\n";
    c += "restore_paused     \"yes\"\n";
    c += "\naudio_output {\n    type \"pipewire\"\n    name \"speaker\"\n}\n";
    // Feeds the spectrum; MPD keeps its own reader open, so nothing blocks.
    c += "\naudio_output {\n    type   \"fifo\"\n    name   \"spectrum\"\n    path   \""
         + fifo.toUtf8() + "\"\n    format \"44100:16:2\"\n}\n";
    return c;
}

void MusicPlayer::ensureService()
{
    const QString path = configPath();
    if (!QFileInfo::exists(path)) {
        const QString home = QDir::homePath();
        QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
        if (music.isEmpty())
            music = home + QStringLiteral("/Music");
        for (const QString &d : {QFileInfo(path).absolutePath(), music,
                                 home + QStringLiteral("/.local/share/mpd/playlists"),
                                 home + QStringLiteral("/.local/state/mpd")})
            QDir().mkpath(d);
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::NewOnly))
            f.write(defaultConfig(home, music, fifoPath()));
    }
    QProcess::startDetached(QStringLiteral("systemctl"),
                            {QStringLiteral("--user"), QStringLiteral("--no-block"),
                             QStringLiteral("start"), QStringLiteral("mpd.socket")});
}

void MusicPlayer::setEndpoint(const QString &endpoint)
{
    if (m_endpoint == endpoint)
        return;
    m_endpoint = endpoint;
    emit endpointChanged();
}

void MusicPlayer::connectToServer()
{
    m_retry.stop();
    m_cmd->open(m_endpoint);
    m_idle->open(m_endpoint);
}

void MusicPlayer::onCommandReady()
{
    m_lost.stop();
    m_ping.start();
    if (!m_connected) {
        m_connected = true;
        emit connectedChanged();
    }
    setError(QString());
    refreshStatus();
    refreshQueue();
    refreshLibrary();
}

void MusicPlayer::onClosed(const QString &reason)
{
    Q_UNUSED(reason)
    m_cmd->close();
    m_idle->close();
    m_tick.stop();
    m_ping.stop();
    const bool first = m_connected && !m_lost.isActive();
    if (first)
        m_lost.start();
    m_retry.start(first ? 50 : m_lost.isActive() ? 300 : 2000);
}

void MusicPlayer::startIdle()
{
    m_idle->send(mpd::command(QStringLiteral("idle"),
                              {QStringLiteral("player"), QStringLiteral("mixer"), QStringLiteral("options"),
                               QStringLiteral("playlist"), QStringLiteral("database")}),
                 [this](bool ok, const mpd::Pairs &pairs, const QString &) {
                     if (!ok)
                         return;
                     bool status = false, queue = false, library = false;
                     for (const auto &p : pairs) {
                         if (p.first != QLatin1String("changed"))
                             continue;
                         if (p.second == QLatin1String("playlist"))
                             queue = true;
                         else if (p.second == QLatin1String("database"))
                             library = true;
                         status = true;
                     }
                     if (status)
                         refreshStatus();
                     if (queue)
                         refreshQueue();
                     if (library)
                         refreshLibrary();
                     startIdle();
                 });
}

void MusicPlayer::refreshStatus()
{
    m_cmd->send(mpd::command(QStringLiteral("status")), [this](bool ok, const mpd::Pairs &pairs, const QString &) {
        if (!ok)
            return;
        const QVariantMap s = mpd::toMap(pairs);
        const QString state = s.value(QStringLiteral("state")).toString();
        m_state = state.isEmpty() ? QStringLiteral("stop") : state;
        m_elapsed = s.value(QStringLiteral("elapsed")).toDouble();
        m_elapsedClock.restart();
        m_duration = s.value(QStringLiteral("duration")).toDouble();
        // The volume of the device is the only one. One that was lowered here before is opened.
        const int volume = s.value(QStringLiteral("volume"), 100).toInt();
        if (volume >= 0 && volume < 100)
            m_cmd->send(mpd::command(QStringLiteral("setvol"), {QStringLiteral("100")}),
                        [](bool, const mpd::Pairs &, const QString &) {});
        m_repeat = s.value(QStringLiteral("repeat")).toInt() == 1;
        m_random = s.value(QStringLiteral("random")).toInt() == 1;
        m_songPos = s.contains(QStringLiteral("song")) ? s.value(QStringLiteral("song")).toInt() : -1;
        m_queueLength = s.value(QStringLiteral("playlistlength")).toInt();
        m_audioText = mpd::formatAudio(s.value(QStringLiteral("audio")).toString());
        const QString error = s.value(QStringLiteral("error")).toString();
        if (!error.isEmpty() && !(relayIsGone() && error.contains(streamAddress()))) {
            // MPD quotes the address and an HTTP number; the name says more.
            const bool stream = !m_stream.isEmpty() && error.contains(comparable(streamAddress()));
            if (stream && !m_lastError.contains(m_stream.value(QStringLiteral("title")).toString()))
                qWarning("media: %s", qPrintable(error));
            setError(stream ? tr("%1 açılamadı.").arg(m_stream.value(QStringLiteral("title")).toString()) : error);
        }
        if (kind() == kPodcast)
            notePosition();
        if (m_state == QLatin1String("play"))
            m_tick.start();
        else
            m_tick.stop();
        emit statusChanged();
        emit elapsedChanged();
        refreshSong();
    });
}

void MusicPlayer::refreshSong()
{
    m_cmd->send(mpd::command(QStringLiteral("currentsong")), [this](bool ok, const mpd::Pairs &pairs, const QString &) {
        if (!ok)
            return;
        QVariantMap song = mpd::toMap(pairs);
        mpd::fillNames(song);
        keepOnlyStream(song);
        if (song == m_song)
            return;
        m_song = song;
        emit songChanged();
    });
}

void MusicPlayer::refreshQueue()
{
    m_cmd->send(mpd::command(QStringLiteral("playlistinfo")), [this](bool ok, const mpd::Pairs &pairs, const QString &) {
        if (!ok)
            return;
        m_queue = mpd::toSongs(pairs);
        emit queueChanged();
        if (relayIsGone() && m_queue.size() == 1
            && m_queue.constFirst().toMap().value(QStringLiteral("file")).toString() == streamAddress())
            renewRelay();
        if (m_song.isEmpty()) {
            keepOnlyStream(m_song);
            if (!m_song.isEmpty())
                emit songChanged();
        }
    });
}

void MusicPlayer::refreshLibrary()
{
    m_cmd->send(mpd::command(QStringLiteral("list"),
                             {QStringLiteral("album"), QStringLiteral("group"), QStringLiteral("albumartist"),
                              QStringLiteral("group"), QStringLiteral("date")}),
                [this](bool ok, const mpd::Pairs &pairs, const QString &) {
                    if (!ok)
                        return;
                    m_albums = mpd::toAlbums(pairs);
                    emit albumsChanged();
                });
    m_cmd->send(mpd::command(QStringLiteral("find"), {QStringLiteral("album"), QString()}),
                [this](bool ok, const mpd::Pairs &pairs, const QString &) {
                    if (!ok)
                        return;
                    const QVariantList songs = mpd::toLooseSongs(pairs);
                    if (songs == m_looseSongs)
                        return;
                    m_looseSongs = songs;
                    emit looseSongsChanged();
                });
}

QStringList MusicPlayer::albumFilter(const QString &album, const QString &artist)
{
    QStringList args{QStringLiteral("album"), album};
    if (!artist.isEmpty())
        args << QStringLiteral("albumartist") << artist;
    return args;
}

void MusicPlayer::loadAlbum(const QString &album, const QString &artist)
{
    m_cmd->send(mpd::command(QStringLiteral("find"), albumFilter(album, artist)),
                [this](bool ok, const mpd::Pairs &pairs, const QString &) {
                    if (!ok)
                        return;
                    m_albumTracks = mpd::toSongs(pairs);
                    emit albumTracksChanged();
                });
}

void MusicPlayer::playAlbum(const QString &album, const QString &artist)
{
    run(QStringLiteral("clear"));
    run(QStringLiteral("findadd"), albumFilter(album, artist));
    run(QStringLiteral("play"), {QStringLiteral("0")});
}

void MusicPlayer::enqueueAlbum(const QString &album, const QString &artist)
{
    run(QStringLiteral("findadd"), albumFilter(album, artist));
}

void MusicPlayer::playLooseSong(int index)
{
    if (index < 0 || index >= m_looseSongs.size())
        return;
    run(QStringLiteral("clear"));
    for (const QVariant &song : std::as_const(m_looseSongs))
        run(QStringLiteral("add"), {song.toMap().value(QStringLiteral("file")).toString()});
    run(QStringLiteral("play"), {QString::number(index)});
}

void MusicPlayer::enqueueLooseSong(int index)
{
    if (index >= 0 && index < m_looseSongs.size())
        run(QStringLiteral("add"), {m_looseSongs.at(index).toMap().value(QStringLiteral("file")).toString()});
}

void MusicPlayer::run(const QString &name, const QStringList &args)
{
    m_cmd->send(mpd::command(name, args), [this](bool ok, const mpd::Pairs &, const QString &error) {
        if (!ok)
            setError(error);
    });
}

void MusicPlayer::setError(const QString &e)
{
    if (m_lastError == e)
        return;
    m_lastError = e;
    emit lastErrorChanged();
}

bool MusicPlayer::playsStream() const
{
    const QString file = m_song.value(QStringLiteral("file")).toString();
    return !file.isEmpty() && !m_stream.isEmpty()
           && comparable(file) == comparable(streamAddress());
}

// What MPD was given: the station itself, or the relay in front of it.
QString MusicPlayer::streamAddress() const
{
    const QString relay = m_stream.value(QStringLiteral("relay")).toString();
    return relay.isEmpty() ? m_stream.value(QStringLiteral("url")).toString() : relay;
}

// MPD has no current song once a stream has ended; it is still the one to play.
void MusicPlayer::keepOnlyStream(QVariantMap &song) const
{
    if (!song.isEmpty() || m_queue.size() != 1)
        return;
    const QVariantMap only = m_queue.constFirst().toMap();
    if (only.value(QStringLiteral("file")).toString().contains(QLatin1String("://")))
        song = only;
}

QString MusicPlayer::kind() const
{
    if (playsStream())
        return m_stream.value(QStringLiteral("kind")).toString();
    // A web address added by another MPD client.
    return m_song.value(QStringLiteral("file")).toString().contains(QLatin1String("://")) ? kRadio : QString();
}

QString MusicPlayer::streamId() const
{
    return playsStream() ? m_stream.value(QStringLiteral("id")).toString() : QString();
}

QString MusicPlayer::title() const
{
    if (playsStream())
        return m_stream.value(QStringLiteral("title")).toString();
    if (kind() == kRadio) {
        const QString name = m_song.value(QStringLiteral("Name")).toString();
        return name.isEmpty() ? QUrl(m_song.value(QStringLiteral("file")).toString()).host() : name;
    }
    return m_song.value(QStringLiteral("Title")).toString();
}

QString MusicPlayer::artist() const
{
    if (kind() == kRadio) {
        // Stations send "Artist - Song" as the title, if they send anything.
        const QString now = m_song.value(QStringLiteral("Title")).toString().simplified();
        return now == title() ? QString() : now;
    }
    if (playsStream())
        return m_stream.value(QStringLiteral("subtitle")).toString();
    return m_song.value(QStringLiteral("Artist")).toString();
}

QString MusicPlayer::album() const
{
    return kind().isEmpty() ? m_song.value(QStringLiteral("Album")).toString() : QString();
}

QString MusicPlayer::date() const
{
    return kind().isEmpty() ? m_song.value(QStringLiteral("Date")).toString().left(4) : QString();
}

QString MusicPlayer::fileType() const
{
    if (!kind().isEmpty())
        return {};
    return QFileInfo(m_song.value(QStringLiteral("file")).toString()).suffix().toUpper();
}

double MusicPlayer::elapsed() const
{
    if (m_state != QLatin1String("play"))
        return m_elapsed;
    double e = m_elapsed + m_elapsedClock.elapsed() / 1000.0;
    return m_duration > 0 ? qMin(e, m_duration) : e;
}

// The address of an earlier session, which MPD still has in its queue.
bool MusicPlayer::relayIsGone() const
{
    return !m_relayed && m_stream.contains(QStringLiteral("relay"));
}

QString MusicPlayer::relayFor(const QString &url)
{
    QString relay;
    if (url.startsWith(QLatin1String("hls+"))) {
        if (!m_stations)
            m_stations = new HlsRelay(this);
        relay = m_stations->open(url.mid(4));
    } else {
        if (!m_episodes)
            m_episodes = new FileRelay(this);
        relay = m_episodes->open(url);
    }
    m_relayed = true;
    return relay;
}

// MPD opened the old address as soon as it started. It gets one that works, and waits.
void MusicPlayer::renewRelay()
{
    m_stream.insert(QStringLiteral("relay"), relayFor(m_stream.value(QStringLiteral("url")).toString()));
    saveStream();
    run(QStringLiteral("clear"));
    run(QStringLiteral("clearerror"));
    run(QStringLiteral("addid"), {streamAddress()});
}

// Where an episode is, for when it has to be opened again. At its end that is the beginning.
void MusicPlayer::notePosition()
{
    if (m_state == QLatin1String("stop"))
        return;
    const double at = elapsed();
    m_stream.insert(QStringLiteral("position"), m_duration > 0 && at > m_duration - 15 ? 0.0 : at);
}

// The relay's address dies with the shell and the stream of a station with every pause, so
// it is opened anew. An episode only waits in a pause.
bool MusicPlayer::connectAgain()
{
    if (!m_stream.contains(QStringLiteral("relay")) || !playsStream()
        || (kind() == kPodcast && m_state != QLatin1String("stop")))
        return false;
    playStream(m_stream);
    return true;
}

void MusicPlayer::togglePause()
{
    if (m_state != QLatin1String("play") && connectAgain())
        return;
    // The station has moved on (and often hung up) during a pause: connect again.
    if (m_state == QLatin1String("pause") && kind() == kRadio) {
        run(QStringLiteral("stop"));
        run(QStringLiteral("play"));
        return;
    }
    if (m_state == QLatin1String("stop"))
        run(QStringLiteral("play"));
    else
        run(QStringLiteral("pause"), {m_state == QLatin1String("play") ? QStringLiteral("1") : QStringLiteral("0")});
}

void MusicPlayer::play(int pos)
{
    if (pos < 0 && m_state != QLatin1String("play") && connectAgain())
        return;
    if (pos < 0)
        run(QStringLiteral("play"));
    else
        run(QStringLiteral("play"), {QString::number(pos)});
}

void MusicPlayer::stop()
{
    if (kind() == kPodcast)
        notePosition();
    run(QStringLiteral("stop"));
}
void MusicPlayer::next() { run(QStringLiteral("next")); }
void MusicPlayer::previous() { run(QStringLiteral("previous")); }

void MusicPlayer::seekRelative(double seconds)
{
    run(QStringLiteral("seekcur"), {(seconds >= 0 ? QStringLiteral("+") : QString()) + QString::number(seconds)});
}

void MusicPlayer::skip(int direction)
{
    const QString what = kind();
    if (what == kRadio)
        return;
    if (!what.isEmpty())
        seekRelative(direction < 0 ? -30 : 30);
    else if (direction < 0)
        previous();
    else
        next();
}

void MusicPlayer::playStream(const QVariantMap &item)
{
    const QString url = item.value(QStringLiteral("url")).toString();
    if (url.isEmpty())
        return;
    setError(QString());
    m_stream = item;
    m_stream.remove(QStringLiteral("relay"));
    const bool episode = item.value(QStringLiteral("kind")).toString() == kPodcast
                         && url.contains(QLatin1String("://"));
    if (episode || url.startsWith(QLatin1String("hls+"))) {
        const QString relay = relayFor(url);
        if (!relay.isEmpty())
            m_stream.insert(QStringLiteral("relay"), relay);
    }
    saveStream();

    const double position = item.value(QStringLiteral("position")).toDouble();
    run(QStringLiteral("clear"));
    run(QStringLiteral("clearerror"));
    m_cmd->send(mpd::command(QStringLiteral("addid"), {streamAddress()}),
                [this, position](bool ok, const mpd::Pairs &, const QString &error) {
        if (!ok) {
            setError(error);
            return;
        }
        if (position <= 0) {
            run(QStringLiteral("play"), {QStringLiteral("0")});
            return;
        }
        // Starts there; from the beginning if the server cannot jump.
        m_cmd->send(mpd::command(QStringLiteral("seek"), {QStringLiteral("0"), QString::number(position, 'f', 1)}),
                    [this](bool ok, const mpd::Pairs &, const QString &) {
            if (!ok)
                run(QStringLiteral("play"), {QStringLiteral("0")});
        });
    });
    emit songChanged();
}

// MPD remembers its queue over a restart, but not what we call the stream in it.
void MusicPlayer::loadStream()
{
    QFile file(streamPath());
    if (file.open(QIODevice::ReadOnly))
        m_stream = QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
}

void MusicPlayer::saveStream() const
{
    QDir().mkpath(QFileInfo(streamPath()).path());
    QSaveFile file(streamPath());
    if (!file.open(QIODevice::WriteOnly)
        || file.write(QJsonDocument(QJsonObject::fromVariantMap(m_stream)).toJson()) < 0 || !file.commit())
        qWarning("media: cannot write %s", qPrintable(streamPath()));
}

void MusicPlayer::toggleRepeat()
{
    run(QStringLiteral("repeat"), {m_repeat ? QStringLiteral("0") : QStringLiteral("1")});
}

void MusicPlayer::toggleRandom()
{
    run(QStringLiteral("random"), {m_random ? QStringLiteral("0") : QStringLiteral("1")});
}

void MusicPlayer::updateDatabase()
{
    run(QStringLiteral("update"));
}
