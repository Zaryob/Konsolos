// The music side of the media app ("Kadran"): an MPD client with the player
// state, the queue and the album library. Two connections: one for commands
// and one that waits in "idle" for changes, so nothing is polled.
#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QElapsedTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class LocalServer;
class MpdConnection;

class MusicPlayer : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(QString state READ state NOTIFY statusChanged)          // play, pause, stop
    Q_PROPERTY(QString title READ title NOTIFY songChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY songChanged)
    Q_PROPERTY(QString album READ album NOTIFY songChanged)
    Q_PROPERTY(QString date READ date NOTIFY songChanged)
    Q_PROPERTY(QString fileType READ fileType NOTIFY songChanged)
    // "radio", "podcast", or empty for a song of the library.
    Q_PROPERTY(QString kind READ kind NOTIFY songChanged)
    // The id given to playStream, while that is what plays.
    Q_PROPERTY(QString streamId READ streamId NOTIFY songChanged)
    Q_PROPERTY(double elapsed READ elapsed NOTIFY elapsedChanged)
    Q_PROPERTY(double duration READ duration NOTIFY statusChanged)
    Q_PROPERTY(bool repeat READ repeat NOTIFY statusChanged)
    Q_PROPERTY(bool random READ random NOTIFY statusChanged)
    Q_PROPERTY(int songPos READ songPos NOTIFY statusChanged)
    Q_PROPERTY(int queueLength READ queueLength NOTIFY statusChanged)
    Q_PROPERTY(QString audioText READ audioText NOTIFY statusChanged)
    Q_PROPERTY(QVariantList queue READ queue NOTIFY queueChanged)
    Q_PROPERTY(QVariantList albums READ albums NOTIFY albumsChanged)
    Q_PROPERTY(QVariantList looseSongs READ looseSongs NOTIFY looseSongsChanged)
    Q_PROPERTY(QVariantList albumTracks READ albumTracks NOTIFY albumTracksChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString endpoint READ endpoint WRITE setEndpoint NOTIFY endpointChanged)
    Q_PROPERTY(QString spectrumSource READ spectrumSource CONSTANT)

public:
    explicit MusicPlayer(QObject *parent = nullptr);
    ~MusicPlayer() override;

    bool connected() const { return m_connected; }
    QString state() const { return m_state; }
    QString title() const;
    QString artist() const;
    QString album() const;
    QString date() const;
    QString kind() const;
    QString streamId() const;
    QString fileType() const;
    double elapsed() const;
    double duration() const { return m_duration; }
    bool repeat() const { return m_repeat; }
    bool random() const { return m_random; }
    int songPos() const { return m_songPos; }
    int queueLength() const { return m_queueLength; }
    QString audioText() const { return m_audioText; }
    QVariantList queue() const { return m_queue; }
    QVariantList albums() const { return m_albums; }
    QVariantList looseSongs() const { return m_looseSongs; }
    QVariantList albumTracks() const { return m_albumTracks; }
    QString lastError() const { return m_lastError; }
    QString endpoint() const { return m_endpoint; }
    void setEndpoint(const QString &endpoint);
    void setPingInterval(int ms) { m_ping.setInterval(ms); }
    QString spectrumSource() const { return fifoPath(); }

    // Writes ~/.config/mpd/mpd.conf on first use and starts the user socket.
    Q_INVOKABLE void ensureService();
    Q_INVOKABLE void connectToServer();

    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void play(int pos = -1);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    // ◀▶: another song; 30 seconds in a podcast; nothing on the radio.
    Q_INVOKABLE void skip(int direction);
    // Plays something that is not in the library, instead of the queue:
    // { url, kind, id, title, subtitle, position }. url is a web address or a file path.
    Q_INVOKABLE void playStream(const QVariantMap &item);
    Q_INVOKABLE void seekRelative(double seconds);
    Q_INVOKABLE void toggleRepeat();
    Q_INVOKABLE void toggleRandom();
    Q_INVOKABLE void refreshLibrary();
    Q_INVOKABLE void loadAlbum(const QString &album, const QString &artist);
    // Replaces the queue with the album and plays it from the first track.
    Q_INVOKABLE void playAlbum(const QString &album, const QString &artist);
    Q_INVOKABLE void enqueueAlbum(const QString &album, const QString &artist);
    // Songs without an album: plays them all, from the one at this index of looseSongs.
    Q_INVOKABLE void playLooseSong(int index);
    Q_INVOKABLE void enqueueLooseSong(int index);
    Q_INVOKABLE void updateDatabase();

    static QString defaultEndpoint();
    static QString configPath();
    // The config written on first use (music in XDG_MUSIC_DIR, spectrum FIFO).
    static QByteArray defaultConfig(const QString &home, const QString &musicDir, const QString &fifoPath);
    static QString fifoPath();

signals:
    void connectedChanged();
    void statusChanged();
    void songChanged();
    void elapsedChanged();
    void queueChanged();
    void albumsChanged();
    void looseSongsChanged();
    void albumTracksChanged();
    void lastErrorChanged();
    void endpointChanged();

private:
    void onCommandReady();
    void onClosed(const QString &reason);
    void startIdle();
    void refreshStatus();
    void refreshSong();
    void refreshQueue();
    void run(const QString &name, const QStringList &args = {});
    void setError(const QString &e);
    bool playsStream() const;
    QString streamAddress() const;
    bool connectAgain();
    bool relayIsGone() const;
    void renewRelay();
    QString relayFor(const QString &url);
    void notePosition();
    void keepOnlyStream(QVariantMap &song) const;
    void loadStream();
    void saveStream() const;
    static QStringList albumFilter(const QString &album, const QString &artist);

    MpdConnection *m_cmd = nullptr;
    MpdConnection *m_idle = nullptr;
    LocalServer *m_stations = nullptr;
    LocalServer *m_episodes = nullptr;
    bool m_relayed = false;     // the address in m_stream is of this session
    QTimer m_retry;
    QTimer m_lost;
    QTimer m_ping;
    QTimer m_tick;
    QElapsedTimer m_elapsedClock;
    QString m_endpoint;
    bool m_connected = false;

    QString m_state = QStringLiteral("stop");
    QVariantMap m_song;
    QVariantMap m_stream;       // what playStream was given last
    double m_elapsed = 0;
    double m_duration = 0;
    bool m_repeat = false;
    bool m_random = false;
    int m_songPos = -1;
    int m_queueLength = 0;
    QString m_audioText;
    QVariantList m_queue;
    QVariantList m_albums;
    QVariantList m_looseSongs;
    QVariantList m_albumTracks;
    QString m_lastError;
};
