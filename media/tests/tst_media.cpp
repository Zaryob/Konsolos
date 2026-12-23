// Media app tests: MPD protocol helpers, the spectrum bands and the player
// against a fake MPD on a local socket.
#include "mpdprotocol.h"
#include "musicplayer.h"
#include "spectrum.h"

#include <QLocalServer>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

namespace {

// Speaks just enough MPD: greets, answers a few commands, and lets the test
// trigger an idle change. Commands are recorded.
class FakeMpd : public QLocalServer
{
public:
    QStringList commands;
    QString state = QStringLiteral("play");
    QList<QLocalSocket *> idlers;

    FakeMpd()
    {
        connect(this, &QLocalServer::newConnection, this, [this] {
            while (QLocalSocket *s = nextPendingConnection()) {
                s->write("OK MPD 0.24.0\n");
                connect(s, &QLocalSocket::readyRead, s, [this, s] {
                    while (s->canReadLine()) {
                        const QByteArray line = s->readLine().trimmed();
                        commands << QString::fromUtf8(line);
                        answer(s, line);
                    }
                });
                connect(s, &QLocalSocket::disconnected, s, [this, s] {
                    idlers.removeAll(s);
                    s->deleteLater();
                });
            }
        });
    }

    ~FakeMpd() override
    {
        // The sockets are our children; their "disconnected" while we are
        // being destroyed must not schedule a second delete.
        for (QLocalSocket *s : findChildren<QLocalSocket *>())
            s->disconnect();
    }

    void answer(QLocalSocket *s, const QByteArray &line)
    {
        if (line.startsWith("idle")) {
            idlers << s;
            return;
        }
        if (line == "status") {
            s->write("volume: 62\nrepeat: 1\nrandom: 0\nsong: 3\nplaylistlength: 11\nstate: " + state.toUtf8()
                     + "\nelapsed: 167.200\nduration: 263.0\naudio: 44100:16:2\nOK\n");
        } else if (line == "currentsong") {
            s->write("file: Kuzey/Liman/04 Gece Treni.flac\nTitle: Gece Treni\nArtist: Kuzey Rüzgârı\n"
                     "Album: Liman\nDate: 1987-05-01\nOK\n");
        } else if (line == "playlistinfo") {
            s->write("file: a.flac\nTitle: A\nduration: 10.0\nfile: b.flac\nTitle: B\nduration: 20.0\nOK\n");
        } else if (line.startsWith("list \"album\"")) {
            s->write("AlbumArtist: Kuzey Rüzgârı\nDate: 1987\nAlbum: Liman\nAlbumArtist: Telsiz\nDate: 2019\n"
                     "Album: Sinyal\nOK\n");
        } else if (line.startsWith("play \"99\"")) {
            s->write("ACK [50@0] {play} song doesn't exist: \"99\"\n");
        } else {
            s->write("OK\n");
        }
    }

    void change(const QByteArray &what)
    {
        for (QLocalSocket *s : std::as_const(idlers))
            s->write("changed: " + what + "\nOK\n");
        idlers.clear();
    }
};

} // namespace

class MediaTest : public QObject
{
    Q_OBJECT

private slots:
    void quoting()
    {
        QCOMPARE(mpd::quote(QStringLiteral("a \"b\" \\c")), QByteArray("\"a \\\"b\\\" \\\\c\""));
        QCOMPARE(mpd::command(QStringLiteral("find"), {QStringLiteral("album"), QStringLiteral("Bakır Çağı")}),
                 QByteArray("find \"album\" \"Bakır Çağı\"\n"));
        QCOMPARE(mpd::quote(QStringLiteral("x\ny")), QByteArray("\"x y\""));
    }

    void parsing()
    {
        const auto pairs = mpd::parsePairs("file: a.flac\nTitle: A: B\nfile: b.ogg\nTime: 5\n");
        QCOMPARE(pairs.size(), 4);
        QCOMPARE(pairs.at(1).second, QStringLiteral("A: B"));
        const QVariantList songs = mpd::toSongs(pairs);
        QCOMPARE(songs.size(), 2);
        QCOMPARE(songs.at(1).toMap().value(QStringLiteral("Time")).toString(), QStringLiteral("5"));

        const QVariantList albums = mpd::toAlbums(mpd::parsePairs(
            "AlbumArtist: X\nDate: 1991-02-03\nAlbum: One\nAlbum: \nDate: 2001\nAlbum: Two\n"));
        QCOMPARE(albums.size(), 2);
        QCOMPARE(albums.at(0).toMap().value(QStringLiteral("date")).toString(), QStringLiteral("1991"));
        QCOMPARE(albums.at(1).toMap().value(QStringLiteral("artist")).toString(), QStringLiteral("X"));

        // Songs without an album tag; the names come from the file when there are no tags.
        const QVariantList loose = mpd::toLooseSongs(mpd::parsePairs(
            "file: Kuzey - Liman.mp3\nTime: 5\nfile: in/an album.mp3\nAlbum: One\nfile: rec/Take 3.ogg\n"
            "file: a - b.mp3\nTitle: Tagged\nArtist: Someone\n"));
        QCOMPARE(loose.size(), 3);
        QCOMPARE(loose.at(0).toMap().value(QStringLiteral("Title")).toString(), QStringLiteral("Liman"));
        QCOMPARE(loose.at(0).toMap().value(QStringLiteral("Artist")).toString(), QStringLiteral("Kuzey"));
        QCOMPARE(loose.at(1).toMap().value(QStringLiteral("Title")).toString(), QStringLiteral("Take 3"));
        QCOMPARE(loose.at(2).toMap().value(QStringLiteral("Title")).toString(), QStringLiteral("Tagged"));

        QCOMPARE(mpd::ackMessage("ACK [50@0] {play} No such song"), QStringLiteral("No such song"));
        QCOMPARE(mpd::formatAudio(QStringLiteral("44100:16:2")), QStringLiteral("44,1 kHz · 16 bit"));
        QCOMPARE(mpd::formatAudio(QStringLiteral("48000:24:2")), QStringLiteral("48 kHz · 24 bit"));
        QCOMPARE(mpd::formatAudio(QStringLiteral("96000:f:2")), QStringLiteral("96 kHz · float"));
        QVERIFY(mpd::formatAudio(QString()).isEmpty());
    }

    void spectrumBands()
    {
        std::vector<float> silence(spectrum::kFftSize, 0.0f);
        for (float v : spectrum::bands(silence, 44100.0))
            QCOMPARE(v, 0.0f);

        // A full-scale 1 kHz sine lights the band around 1 kHz most.
        std::vector<float> sine(spectrum::kFftSize);
        for (int i = 0; i < spectrum::kFftSize; ++i)
            sine[size_t(i)] = float(std::sin(2.0 * M_PI * 1000.0 * i / 44100.0));
        const QVector<float> b = spectrum::bands(sine, 44100.0);
        const int top = int(std::max_element(b.begin(), b.end()) - b.begin());
        const double f0 = 40.0 * std::pow(16000.0 / 40.0, double(top) / spectrum::kBands);
        const double f1 = 40.0 * std::pow(16000.0 / 40.0, double(top + 1) / spectrum::kBands);
        QVERIFY2(f0 <= 1100 && f1 >= 900, qPrintable(QStringLiteral("band %1: %2-%3 Hz").arg(top).arg(f0).arg(f1)));
        QVERIFY(b[top] > 0.85f);
        QVERIFY(b[0] < 0.5f);
    }

    void playerFollowsServer()
    {
        QTemporaryDir dir;
        FakeMpd server;
        QVERIFY(server.listen(dir.filePath(QStringLiteral("mpd.sock"))));

        MusicPlayer p;
        p.setEndpoint(server.fullServerName());
        p.connectToServer();
        QTRY_VERIFY_WITH_TIMEOUT(p.connected(), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(p.title(), QStringLiteral("Gece Treni"), 3000);
        QCOMPARE(p.state(), QStringLiteral("play"));
        QCOMPARE(p.volume(), 62);
        QVERIFY(p.repeat());
        QCOMPARE(p.songPos(), 3);
        QCOMPARE(p.date(), QStringLiteral("1987"));
        QCOMPARE(p.fileType(), QStringLiteral("FLAC"));
        QCOMPARE(p.audioText(), QStringLiteral("44,1 kHz · 16 bit"));
        QTRY_COMPARE_WITH_TIMEOUT(p.queue().size(), 2, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(p.albums().size(), 2, 3000);
        QVERIFY(p.elapsed() >= 167.2);

        // The idle connection was registered and a change refreshes the state.
        QTRY_COMPARE_WITH_TIMEOUT(server.idlers.size(), 1, 3000);
        server.state = QStringLiteral("pause");
        server.change("player");
        QTRY_COMPARE_WITH_TIMEOUT(p.state(), QStringLiteral("pause"), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(server.idlers.size(), 1, 3000);   // idle again

        // Commands go out quoted; pause toggles back.
        p.togglePause();
        QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("pause \"0\"")), 3000);
        p.playAlbum(QStringLiteral("Liman"), QStringLiteral("Kuzey Rüzgârı"));
        QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(
            QStringLiteral("findadd \"album\" \"Liman\" \"albumartist\" \"Kuzey Rüzgârı\"")), 3000);
        p.changeVolume(50);
        QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("setvol \"100\"")), 3000);

        // An ACK becomes lastError.
        p.play(99);
        QTRY_VERIFY_WITH_TIMEOUT(p.lastError().contains(QStringLiteral("doesn't exist")), 3000);
    }

    void reconnects()
    {
        QTemporaryDir dir;
        auto server = std::make_unique<FakeMpd>();
        const QString path = dir.filePath(QStringLiteral("mpd.sock"));
        QVERIFY(server->listen(path));
        MusicPlayer p;
        p.setEndpoint(path);
        p.connectToServer();
        QTRY_VERIFY_WITH_TIMEOUT(p.connected(), 3000);
        server.reset();
        QTRY_VERIFY_WITH_TIMEOUT(!p.connected(), 3000);
        server = std::make_unique<FakeMpd>();
        QVERIFY(server->listen(path));
        QTRY_VERIFY_WITH_TIMEOUT(p.connected(), 6000);
    }

    void defaultConfig()
    {
        const QByteArray c = MusicPlayer::defaultConfig(QStringLiteral("/home/u"), QStringLiteral("/home/u/Music"),
                                                        QStringLiteral("/home/u/.local/state/mpd/fifo"));
        QVERIFY(c.contains("music_directory    \"/home/u/Music\""));
        QVERIFY(c.contains("type \"pipewire\""));
        QVERIFY(c.contains("path   \"/home/u/.local/state/mpd/fifo\""));
        QVERIFY(c.contains("format \"44100:16:2\""));
        // No network listener in the config; the socket unit decides.
        QVERIFY(!c.contains("bind_to_address"));
    }
};

QTEST_MAIN(MediaTest)
#include "tst_media.moc"
