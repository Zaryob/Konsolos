#include "musicplayer.h"

#include "mpdconnection.h"
#include "mpdprotocol.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <unistd.h>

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
    m_retry.setInterval(2000);
    connect(&m_retry, &QTimer::timeout, this, &MusicPlayer::connectToServer);

    // The elapsed time moves locally while playing; MPD does not push it.
    m_tick.setInterval(250);
    connect(&m_tick, &QTimer::timeout, this, &MusicPlayer::elapsedChanged);
}

MusicPlayer::~MusicPlayer() = default;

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
    if (m_connected) {
        m_connected = false;
        emit connectedChanged();
    }
    m_retry.start();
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
        m_volume = s.contains(QStringLiteral("volume")) ? s.value(QStringLiteral("volume")).toInt() : -1;
        m_repeat = s.value(QStringLiteral("repeat")).toInt() == 1;
        m_random = s.value(QStringLiteral("random")).toInt() == 1;
        m_songPos = s.contains(QStringLiteral("song")) ? s.value(QStringLiteral("song")).toInt() : -1;
        m_queueLength = s.value(QStringLiteral("playlistlength")).toInt();
        m_audioText = mpd::formatAudio(s.value(QStringLiteral("audio")).toString());
        if (s.contains(QStringLiteral("error")))
            setError(s.value(QStringLiteral("error")).toString());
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

QString MusicPlayer::title() const
{
    return m_song.value(QStringLiteral("Title")).toString();
}

QString MusicPlayer::fileType() const
{
    return QFileInfo(m_song.value(QStringLiteral("file")).toString()).suffix().toUpper();
}

double MusicPlayer::elapsed() const
{
    if (m_state != QLatin1String("play"))
        return m_elapsed;
    double e = m_elapsed + m_elapsedClock.elapsed() / 1000.0;
    return m_duration > 0 ? qMin(e, m_duration) : e;
}

void MusicPlayer::togglePause()
{
    if (m_state == QLatin1String("stop"))
        run(QStringLiteral("play"));
    else
        run(QStringLiteral("pause"), {m_state == QLatin1String("play") ? QStringLiteral("1") : QStringLiteral("0")});
}

void MusicPlayer::play(int pos)
{
    if (pos < 0)
        run(QStringLiteral("play"));
    else
        run(QStringLiteral("play"), {QString::number(pos)});
}

void MusicPlayer::stop() { run(QStringLiteral("stop")); }
void MusicPlayer::next() { run(QStringLiteral("next")); }
void MusicPlayer::previous() { run(QStringLiteral("previous")); }

void MusicPlayer::changeVolume(int delta)
{
    if (m_volume < 0)
        return;   // no mixer
    run(QStringLiteral("setvol"), {QString::number(qBound(0, m_volume + delta, 100))});
}

void MusicPlayer::seekRelative(double seconds)
{
    run(QStringLiteral("seekcur"), {(seconds >= 0 ? QStringLiteral("+") : QString()) + QString::number(seconds)});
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
