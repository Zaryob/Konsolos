// Media app tests: MPD protocol helpers, the spectrum bands and the player
// against a fake MPD on a local socket, the radio and the podcasts
// against a local web server.
#include "filerelay.h"
#include "mpdprotocol.h"
#include "musicplayer.h"
#include "podcastfeed.h"
#include "podcasts.h"
#include "radiobrowser.h"
#include "spectrum.h"
#include "web.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include <cmath>

namespace {

// Speaks just enough MPD: greets, answers a few commands, and lets the test
// trigger an idle change. Commands are recorded.
class FakeMpd : public QLocalServer
{
public:
    QStringList commands;
    QString state = QStringLiteral("play");
    QByteArray song;        // the answer to currentsong, when it is not the usual one
    QByteArray queue;       // the same for playlistinfo
    QByteArray error;       // reported by status
    bool canSeek = true;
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
                     + "\nelapsed: 167.200\nduration: 263.0\naudio: 44100:16:2\n" + error + "OK\n");
        } else if (line == "currentsong" && !song.isEmpty()) {
            s->write(song + "OK\n");
        } else if (line.startsWith("seek ") && !canSeek) {
            s->write("ACK [5@0] {seek} Not seekable\n");
        } else if (line == "currentsong") {
            s->write("file: Kuzey/Liman/04 Gece Treni.flac\nTitle: Gece Treni\nArtist: Kuzey Rüzgârı\n"
                     "Album: Liman\nDate: 1987-05-01\nOK\n");
        } else if (line == "playlistinfo" && !queue.isEmpty()) {
            s->write(queue + "OK\n");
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

// Answers every GET with the body set for its path, 404 when there is none.
class FakeWeb : public QTcpServer
{
public:
    QHash<QString, QByteArray> bodies;
    QStringList requests;       // the request lines
    QByteArray lastHeaders;
    QByteArray extraHeaders;    // sent with every answer

    FakeWeb()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection()) {
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, s, [this, s] {
                    if (!s->peek(65536).contains("\r\n\r\n"))
                        return;
                    lastHeaders = s->readAll();
                    const QString line = QString::fromUtf8(lastHeaders.left(lastHeaders.indexOf("\r\n")));
                    requests << line;
                    const QString path = line.section(QLatin1Char(' '), 1, 1).section(QLatin1Char('?'), 0, 0);
                    const bool known = bodies.contains(path);
                    const QByteArray body = bodies.value(path);
                    s->write((known ? "HTTP/1.1 200 OK" : "HTTP/1.1 404 Not Found")
                             + QByteArray("\r\nConnection: close\r\nContent-Length: ")
                             + QByteArray::number(body.size()) + "\r\n" + extraHeaders + "\r\n" + body);
                    s->disconnectFromHost();
                });
            }
        });
    }
    QString address(const QString &path = {}) const
    {
        return QStringLiteral("http://127.0.0.1:%1").arg(serverPort()) + path;
    }
};

// As the directory writes it.
QJsonObject station(const char *id, const char *name, const char *url, int hls, const char *codec, int bitrate)
{
    return {{QStringLiteral("stationuuid"), QString::fromUtf8(id)}, {QStringLiteral("name"), QString::fromUtf8(name)},
            {QStringLiteral("url"), QStringLiteral("http://a.example/list.pls")},
            {QStringLiteral("url_resolved"), QString::fromUtf8(url)}, {QStringLiteral("hls"), hls},
            {QStringLiteral("codec"), QString::fromUtf8(codec)}, {QStringLiteral("bitrate"), bitrate},
            {QStringLiteral("tags"), QStringLiteral("pop,rock")}};
}

// A feed with these episodes: guid, title, day of December, length, address of the sound.
struct Item { const char *guid; const char *title; int day; const char *length; QString url; };
QByteArray feed(const char *title, const QList<Item> &items)
{
    QByteArray out = "<?xml version='1.0' encoding='UTF-8'?>"
                     "<rss xmlns:itunes='http://www.itunes.com/dtds/podcast-1.0.dtd'><channel><title>"
                     + QByteArray(title) + "</title><itunes:author>Someone</itunes:author>"
                     "<image><title>not this</title></image>";
    for (const Item &i : items) {
        out += "<item><title>" + QByteArray(i.title) + "</title><itunes:title>not this</itunes:title><guid>"
               + i.guid + "</guid><pubDate>" + QByteArray::number(i.day) + " Dec 2026 06:00:00 GMT</pubDate>"
               "<itunes:duration>" + i.length + "</itunes:duration><enclosure type='audio/mpeg' url='"
               + i.url.toUtf8() + "'/></item>";
    }
    return out + "</channel></rss>";
}

} // namespace

class MediaTest : public QObject
{
    Q_OBJECT

private slots:
    // Settings and state go to a test folder, which starts empty.
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
    void init()
    {
        for (const auto place : {QStandardPaths::GenericConfigLocation, QStandardPaths::GenericStateLocation,
                                 QStandardPaths::GenericDataLocation})
            QDir(QStandardPaths::writableLocation(place) + QStringLiteral("/konsolos")).removeRecursively();
    }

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
        QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("setvol \"100\"")), 3000);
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

        // An ACK becomes lastError.
        p.play(99);
        QTRY_VERIFY_WITH_TIMEOUT(p.lastError().contains(QStringLiteral("doesn't exist")), 3000);
    }

    void playsRadio()
    {
        QTemporaryDir dir;
        FakeMpd server;
        const QString path = dir.filePath(QStringLiteral("mpd.sock"));
        QVERIFY(server.listen(path));
        const QString url = QStringLiteral("https://user:secret@radio.example/live");
        {
            MusicPlayer p;
            p.setEndpoint(path);
            p.connectToServer();
            QTRY_COMPARE_WITH_TIMEOUT(p.title(), QStringLiteral("Gece Treni"), 3000);
            QCOMPARE(p.kind(), QString());
            // MPD reports the address without the password; the song comes from the station.
            server.song = "file: https://radio.example/live\nTitle: Someone - A Song\nName: srv12\n";
            p.playStream({{QStringLiteral("kind"), QStringLiteral("radio")}, {QStringLiteral("id"), QStringLiteral("s1")},
                          {QStringLiteral("url"), url}, {QStringLiteral("title"), QStringLiteral("Test FM")}});
            QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("play \"0\"")), 3000);
            const qsizetype clear = server.commands.indexOf(QStringLiteral("clear"));
            const qsizetype add = server.commands.indexOf(QStringLiteral("addid \"%1\"").arg(url));
            QVERIFY(clear >= 0 && add > clear);
            server.change("player");
            QTRY_COMPARE_WITH_TIMEOUT(p.kind(), QStringLiteral("radio"), 3000);
            QCOMPARE(p.title(), QStringLiteral("Test FM"));
            QCOMPARE(p.artist(), QStringLiteral("Someone - A Song"));
            QCOMPARE(p.streamId(), QStringLiteral("s1"));
            QCOMPARE(p.fileType(), QString());

            // There is no other song to go to, so nothing is sent.
            p.skip(1);
            // After a pause the station is connected again.
            QTRY_COMPARE_WITH_TIMEOUT(server.idlers.size(), 1, 3000);
            server.state = QStringLiteral("pause");
            server.change("player");
            QTRY_COMPARE_WITH_TIMEOUT(p.state(), QStringLiteral("pause"), 3000);
            p.togglePause();
            QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("stop")), 3000);
            QVERIFY(!server.commands.contains(QStringLiteral("next")));
            QVERIFY(!server.commands.contains(QStringLiteral("pause \"0\"")));
        }
        // The name is still known after a restart.
        MusicPlayer again;
        again.setEndpoint(path);
        again.connectToServer();
        QTRY_COMPARE_WITH_TIMEOUT(again.title(), QStringLiteral("Test FM"), 3000);

        // A station added by another program has only what MPD tells.
        QTRY_COMPARE_WITH_TIMEOUT(server.idlers.size(), 1, 3000);
        server.song = "file: http://other.example:8000/stream\n";
        server.change("player");
        QTRY_COMPARE_WITH_TIMEOUT(again.title(), QStringLiteral("other.example"), 3000);
        QCOMPARE(again.kind(), QStringLiteral("radio"));
    }

    void playsHls()
    {
        QTemporaryDir dir;
        const auto script = [&dir](const char *body) {
            const QString path = dir.filePath(QStringLiteral("ffmpeg"));
            QFile::remove(path);
            QFile file(path);
            if (file.open(QIODevice::WriteOnly))
                file.write(QByteArray("#!/bin/sh\n") + body);
            file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
            qputenv("KONSOLOS_FFMPEG", path.toUtf8());
        };
        const auto get = [](const QUrl &url, const QByteArray &path) {
            QTcpSocket socket;
            socket.connectToHost(url.host(), quint16(url.port()));
            socket.write("GET " + path + " HTTP/1.1\r\nHost: x\r\n\r\n");
            QByteArray answer;
            (void)QTest::qWaitFor([&] { answer += socket.readAll(); return answer.contains("\r\n\r\n") && (answer.contains("SOUND")
                                      || socket.state() == QAbstractSocket::UnconnectedState); }, 5000);
            return answer;
        };
        FakeMpd server;
        const QString path = dir.filePath(QStringLiteral("mpd.sock"));
        QVERIFY(server.listen(path));
        MusicPlayer p;
        p.setEndpoint(path);
        p.connectToServer();
        QTRY_COMPARE_WITH_TIMEOUT(p.title(), QStringLiteral("Gece Treni"), 3000);

        const auto added = [&server] {
            const QStringList adds = server.commands.filter(QStringLiteral("addid"));
            return adds.isEmpty() ? QUrl() : QUrl(adds.last().section(QLatin1Char('"'), 1, 1));
        };
        // MPD gets an address on this machine, not the playlist.
        p.playStream({{QStringLiteral("kind"), QStringLiteral("radio")}, {QStringLiteral("id"), QStringLiteral("h1")},
                      {QStringLiteral("url"), QStringLiteral("hls+https://radio.example/live.m3u8")},
                      {QStringLiteral("title"), QStringLiteral("HLS FM")}});
        QTRY_VERIFY_WITH_TIMEOUT(!added().isEmpty(), 3000);
        const QUrl first = added();
        QCOMPARE(first.host(), QStringLiteral("127.0.0.1"));
        QVERIFY(!first.toString().contains(QStringLiteral("radio.example")));
        QTRY_COMPARE_WITH_TIMEOUT(server.idlers.size(), 1, 3000);
        server.song = "file: " + first.toEncoded() + '\n';
        server.change("player");
        QTRY_COMPARE_WITH_TIMEOUT(p.title(), QStringLiteral("HLS FM"), 3000);
        QCOMPARE(p.streamId(), QStringLiteral("h1"));

        // The sound of ffmpeg comes back; ffmpeg reads the station and no file.
        const QByteArray log = dir.filePath(QStringLiteral("args")).toUtf8();
        script("echo \"$@\" > \"$(dirname \"$0\")/args\"; echo SOUND; sleep 5\n");
        const QByteArray answer = get(first, first.path().toUtf8());
        QVERIFY2(answer.startsWith("HTTP/1.0 200 ") && answer.contains("SOUND"), answer.constData());
        QFile args(QString::fromUtf8(log));
        QVERIFY(args.open(QIODevice::ReadOnly));
        const QByteArray said = args.readAll();
        QVERIFY(said.contains("-i https://radio.example/live.m3u8 "));
        QVERIFY(said.contains("-protocol_whitelist http,https,tcp,tls,crypto "));

        // Nobody else gets it, and a dead station is an error.
        QVERIFY(get(first, "/").startsWith("HTTP/1.0 404 "));
        script("echo no such station >&2; exit 1\n");
        QTest::ignoreMessage(QtWarningMsg, "radio: ffmpeg stopped: no such station");
        QVERIFY(get(first, first.path().toUtf8()).startsWith("HTTP/1.0 502 "));

        // After a pause it is opened anew, under another address.
        QTRY_COMPARE_WITH_TIMEOUT(server.idlers.size(), 1, 3000);
        server.state = QStringLiteral("pause");
        server.change("player");
        QTRY_COMPARE_WITH_TIMEOUT(p.state(), QStringLiteral("pause"), 3000);
        p.togglePause();
        QTRY_VERIFY_WITH_TIMEOUT(added() != first, 3000);
        QVERIFY(!server.commands.contains(QStringLiteral("pause \"0\"")));

        // The next session finds MPD with an address that nobody serves any more: no error
        // is shown, and the station waits under a new one.
        const QUrl old = added();
        server.song = server.queue = "file: " + old.toEncoded() + '\n';
        server.error = "error: Failed to decode \"" + old.toEncoded() + "\"; Could not connect to server\n";
        server.commands.clear();
        MusicPlayer next;
        next.setEndpoint(path);
        QSignalSpy errors(&next, &MusicPlayer::lastErrorChanged);
        next.connectToServer();
        QTRY_VERIFY_WITH_TIMEOUT(!added().isEmpty() && added() != old, 3000);
        QVERIFY(server.commands.contains(QStringLiteral("clearerror")));
        QVERIFY(server.commands.filter(QRegularExpression(QStringLiteral("^(play|seek) "))).isEmpty());
        QCOMPARE(errors.size(), 0);
        server.song = server.queue = "file: " + added().toEncoded() + '\n';
        server.error.clear();
        QTRY_VERIFY_WITH_TIMEOUT(!server.idlers.isEmpty(), 3000);
        server.change("playlist");
        QTRY_COMPARE_WITH_TIMEOUT(next.title(), QStringLiteral("HLS FM"), 3000);
        QCOMPARE(server.commands.filter(QStringLiteral("addid")).size(), 1);
        QCOMPARE(errors.size(), 0);
        qunsetenv("KONSOLOS_FFMPEG");
    }

    // Podcast servers: one that can jump without saying so and hangs up early, one that
    // cannot jump, and one without the file.
    void episodes()
    {
        QByteArray sound;
        for (int i = 0; sound.size() < 900000; ++i)
            sound += QByteArray::number(i) + ' ';
        QTcpServer web;
        int requests = 0;
        QVERIFY(web.listen(QHostAddress::LocalHost));
        connect(&web, &QTcpServer::newConnection, &web, [&] {
            QTcpSocket *s = web.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [&, s] {
                const QByteArray request = s->readAll();
                ++requests;
                const qint64 from = request.mid(request.toLower().indexOf("range: bytes=") + 13).split('-').first().toLongLong();
                if (request.startsWith("GET /gone")) {
                    s->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                } else if (request.startsWith("GET /whole")) {
                    s->write("HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\nContent-Length: " + QByteArray::number(sound.size())
                             + "\r\nConnection: close\r\n\r\n" + sound);
                } else {
                    s->write("HTTP/1.1 206 Partial Content\r\nContent-Type: audio/mpeg\r\nContent-Length: "
                             + QByteArray::number(sound.size() - from) + "\r\nContent-Range: bytes " + QByteArray::number(from) + '-'
                             + QByteArray::number(sound.size() - 1) + '/' + QByteArray::number(sound.size())
                             + "\r\nConnection: close\r\n\r\n" + sound.mid(from, 400000));
                }
                s->disconnectFromHost();
            });
        });
        FileRelay relay;
        const auto get = [&](const char *file, const QByteArray &range) {
            const QUrl url(relay.open(QStringLiteral("http://127.0.0.1:%1/%2").arg(web.serverPort()).arg(QLatin1String(file))));
            QTcpSocket socket;
            socket.connectToHost(url.host(), quint16(url.port()));
            socket.write("GET " + url.path().toUtf8() + " HTTP/1.1\r\n" + range + "\r\n");
            QByteArray answer;
            (void)QTest::qWaitFor([&] { answer += socket.readAll(); return socket.state() == QAbstractSocket::UnconnectedState; }, 8000);
            answer += socket.readAll();
            const qsizetype end = answer.indexOf("\r\n\r\n") + 4;
            return std::pair(answer.left(end), answer.mid(end));
        };
        auto [head, body] = get("jumps", "");
        QVERIFY2(head.startsWith("HTTP/1.1 200 ") && head.contains("Accept-Ranges: bytes")
                 && head.contains("Content-Length: " + QByteArray::number(sound.size())), head.constData());
        QVERIFY(body == sound);
        QCOMPARE(requests, 3);          // it hung up twice

        std::tie(head, body) = get("jumps", "Range: bytes=700001-\r\n");
        QVERIFY2(head.startsWith("HTTP/1.1 206 ") && head.contains("Content-Range: bytes 700001-"), head.constData());
        QVERIFY(body == sound.mid(700001));

        std::tie(head, body) = get("whole", "");
        QVERIFY(head.startsWith("HTTP/1.1 200 ") && !head.contains("Accept-Ranges"));
        QVERIFY(body == sound);
        std::tie(head, body) = get("whole", "Range: bytes=700001-\r\n");
        QVERIFY2(head.startsWith("HTTP/1.1 416 ") && body.isEmpty(), head.constData());

        QTest::ignoreMessage(QtWarningMsg, "podcast: the server answered 404");
        std::tie(head, body) = get("gone", "");
        QVERIFY2(head.startsWith("HTTP/1.1 404 "), head.constData());
    }

    void webText()
    {
        QCOMPARE(web::plain(QStringLiteral("  A &amp; B\n\tC&#39;s ")), QStringLiteral("A & B C's"));
        QCOMPARE(web::plain(QStringLiteral("abcdef"), 4), QStringLiteral("abc…"));
        QVERIFY(web::isWebAddress(QStringLiteral("https://a.example/x")));
        QVERIFY(!web::isWebAddress(QStringLiteral("file:///etc/passwd")));
        QVERIFY(!web::isWebAddress(QStringLiteral("http://")));

        // In the language of the interface where Qt knows it, in English otherwise.
        const QLocale before;
        QLocale::setDefault(QLocale(QLocale::Turkish, QLocale::Turkey));
        QCOMPARE(web::countryName(QStringLiteral("TR")), QStringLiteral("Türkiye"));
        QCOMPARE(web::countryName(QStringLiteral("DE")), QStringLiteral("Germany"));
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedKingdom));
        QVERIFY(web::countryName(QStringLiteral("TR")).startsWith(QLatin1Char('T')));
        QCOMPARE(web::countryName(QString()), QString());
        QLocale::setDefault(before);
    }

    void radioDirectory()
    {
        FakeWeb server;
        const QString search = QStringLiteral("/json/stations/search");
        server.bodies.insert(search, QJsonDocument(QJsonArray{
            station("1", " Bir\tFM ", "http://a.example/x", 0, "MP3", 128),
            station("2", "İki FM", "https://b.example/live.m3u8", 1, "UNKNOWN", 0),
            station("3", "same address", "http://a.example/x", 0, "MP3", 64),
            station("4", "not the web", "file:///etc/passwd", 0, "MP3", 64),
            station("5", "", "http://c.example/", 0, "MP3", 64),
            station("6", "Moved FM", "http://12345.live.streamtheworld.com/TEST_FMAAC_SC", 0, "AAC", 64)}).toJson());
        qputenv("KONSOLOS_RADIO_SERVER", server.address().toUtf8());
        RadioBrowser radio;
        radio.loadPopular();
        QVERIFY(radio.loading());
        QTRY_COMPARE_WITH_TIMEOUT(radio.popular().size(), 3, 3000);
        QVERIFY(!radio.loading());
        QVERIFY(server.lastHeaders.toLower().contains("user-agent: konsolos/"));
        const QVariantMap first = radio.popular().at(0).toMap();
        QCOMPARE(first.value(QStringLiteral("name")).toString(), QStringLiteral("Bir FM"));
        QCOMPARE(first.value(QStringLiteral("tags")).toString(), QStringLiteral("pop, rock"));
        const QVariantMap second = radio.popular().at(1).toMap();
        QCOMPARE(second.value(QStringLiteral("url")).toString(), QStringLiteral("hls+https://b.example/live.m3u8"));
        QCOMPARE(second.value(QStringLiteral("codec")).toString(), QString());
        QCOMPARE(radio.popular().at(2).toMap().value(QStringLiteral("url")).toString(),
                 QStringLiteral("https://playerservices.streamtheworld.com/api/livestream-redirect/TEST_FMAAC_SC"));

        // Asked once only; a search sends the words, whatever is in them.
        radio.loadPopular();
        QCOMPARE(server.requests.size(), 1);
        radio.search(QStringLiteral(" rock  & 90+ "));
        QTRY_COMPARE_WITH_TIMEOUT(radio.query(), QStringLiteral("rock & 90+"), 3000);
        QVERIFY2(server.requests.last().contains(QStringLiteral("name=rock%20%26%2090%2B&")), qPrintable(server.requests.last()));
        QCOMPARE(radio.results().size(), 3);
        radio.clearSearch();
        QVERIFY(radio.query().isEmpty() && radio.results().isEmpty());

        // Favourites are written to disk.
        radio.toggleFavorite(second);
        QVERIFY(radio.isFavorite(QStringLiteral("2")));
        RadioBrowser again;
        QCOMPARE(again.favorites().size(), 1);
        QCOMPARE(again.favorites().at(0).toMap().value(QStringLiteral("name")).toString(), QStringLiteral("İki FM"));
        again.toggleFavorite(second);
        QVERIFY(again.favorites().isEmpty());

        // An error is told, and the next try starts clean.
        server.bodies.clear();
        radio.search(QStringLiteral("x"));
        QTRY_VERIFY_WITH_TIMEOUT(!radio.error().isEmpty(), 3000);
        qunsetenv("KONSOLOS_RADIO_SERVER");
    }

    void playsPodcast()
    {
        QTemporaryDir dir;
        FakeMpd server;
        const QString path = dir.filePath(QStringLiteral("mpd.sock"));
        QVERIFY(server.listen(path));
        MusicPlayer p;
        p.setEndpoint(path);
        p.connectToServer();
        QTRY_VERIFY_WITH_TIMEOUT(p.connected(), 3000);
        server.song = "file: /home/u/Podcasts/a.mp3\nTitle: tag\nAlbum: tag\n";
        const QVariantMap item{{QStringLiteral("kind"), QStringLiteral("podcast")}, {QStringLiteral("id"), QStringLiteral("e1")},
                               {QStringLiteral("url"), QStringLiteral("/home/u/Podcasts/a.mp3")},
                               {QStringLiteral("title"), QStringLiteral("Episode")},
                               {QStringLiteral("subtitle"), QStringLiteral("Show")}, {QStringLiteral("position"), 754.25}};
        // Starts where it was left, not at the beginning.
        p.playStream(item);
        QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("seek \"0\" \"754.2\""))
                                 || server.commands.contains(QStringLiteral("seek \"0\" \"754.3\"")), 3000);
        QVERIFY(!server.commands.contains(QStringLiteral("play \"0\"")));
        server.change("player");
        QTRY_COMPARE_WITH_TIMEOUT(p.kind(), QStringLiteral("podcast"), 3000);
        QCOMPARE(p.title(), QStringLiteral("Episode"));
        QCOMPARE(p.artist(), QStringLiteral("Show"));
        QCOMPARE(p.album(), QString());

        p.skip(-1);
        QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("seekcur \"-30\"")), 3000);
        p.skip(1);
        QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("seekcur \"+30\"")), 3000);

        // A server that cannot jump: from the beginning.
        server.canSeek = false;
        p.playStream(item);
        QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("play \"0\"")), 3000);
        QVERIFY(p.lastError().isEmpty());
    }

    void podcastFeeds()
    {
        const podcast::Feed f = podcast::parseFeed(feed("A &amp; B", {
            {"g1", "Old", 2, "3661", QStringLiteral("http://a.example/1.mp3")},
            {"g2", "Tom &amp;amp; Jerry", 9, "1:02:03", QStringLiteral("http://a.example/2.mp3")},
            {"g2", "Twice", 9, "10", QStringLiteral("http://a.example/2b.mp3")},
            {"g3", "Not the web", 9, "10", QStringLiteral("file:///etc/passwd")}}));
        QCOMPARE(f.title, QStringLiteral("A & B"));
        QCOMPARE(f.author, QStringLiteral("Someone"));
        QCOMPARE(f.episodes.size(), 2);
        QCOMPARE(f.episodes.at(0).title, QStringLiteral("Tom & Jerry"));     // newest first
        QCOMPARE(f.episodes.at(0).seconds, 3723);
        QCOMPARE(f.episodes.at(1).seconds, 3661);
        QCOMPARE(f.episodes.at(1).date, QDateTime(QDate(2026, 12, 2), QTime(6, 0), QTimeZone::UTC));

        // Cut off in the middle: what came before it is kept. Not a feed at all: nothing.
        QByteArray cut = feed("X", {{"a", "A", 1, "1", QStringLiteral("http://a.example/a.mp3")},
                                    {"b", "B", 2, "1", QStringLiteral("http://a.example/b.mp3")}});
        cut.truncate(cut.lastIndexOf("<guid>"));
        QCOMPARE(podcast::parseFeed(cut).episodes.size(), 1);
        QVERIFY(podcast::parseFeed("<html><body>Sign in</body></html>").episodes.isEmpty());
        QVERIFY(podcast::parseFeed("").episodes.isEmpty());

        QCOMPARE(podcast::parseDuration(QStringLiteral("62:03")), 3723);
        QCOMPARE(podcast::parseDuration(QStringLiteral("soon")), 0);
        QCOMPARE(podcast::parseDate(QStringLiteral("Thu, 24 Dec 2026 00:05:00 -0500")),
                 QDateTime(QDate(2026, 12, 24), QTime(5, 5), QTimeZone::UTC));
        QCOMPARE(podcast::parseDate(QStringLiteral("Thu, 24 Dec 2026 00:05:00 EST")),
                 QDateTime(QDate(2026, 12, 24), QTime(5, 5), QTimeZone::UTC));
        QVERIFY(!podcast::parseDate(QStringLiteral("yesterday")).isValid());

        QCOMPARE(podcast::feedAddress(QStringLiteral("feed://a.example/rss")), QStringLiteral("https://a.example/rss"));
        QCOMPARE(podcast::feedAddress(QStringLiteral("feed:https://a.example/rss")), QStringLiteral("https://a.example/rss"));
        QCOMPARE(podcast::feedAddress(QStringLiteral("a.example/rss")), QStringLiteral("https://a.example/rss"));
        QCOMPARE(podcast::feedAddress(QStringLiteral("deniz fenerleri")), QString());
        QCOMPARE(podcast::feedAddress(QStringLiteral("history")), QString());

        QCOMPARE(podcast::fileName(QStringLiteral("../a/b: \"c\"?.")), QStringLiteral("a b c"));
        QCOMPARE(podcast::fileName(QStringLiteral("...")), QStringLiteral("podcast"));
        QVERIFY(podcast::fileName(QString(300, QChar(0x20AC))).toUtf8().size() <= 200);
    }

    void podcastShows()
    {
        QTemporaryDir dir;
        FakeWeb server;
        const auto sound = [&server](const char *name) { return server.address(QLatin1String(name)); };
        const QString address = server.address(QStringLiteral("/feed"));
        server.bodies.insert(QStringLiteral("/search"), QJsonDocument(QJsonObject{{QStringLiteral("results"), QJsonArray{
            QJsonObject{{QStringLiteral("collectionName"), QStringLiteral("Lights")}, {QStringLiteral("artistName"), QStringLiteral("Someone")},
                        {QStringLiteral("feedUrl"), address}, {QStringLiteral("trackCount"), 2}},
            QJsonObject{{QStringLiteral("collectionName"), QStringLiteral("no feed")}}}}}).toJson());
        server.bodies.insert(QStringLiteral("/feed"), feed("Lights", {{"1", "One", 1, "600", sound("/1.mp3")},
                                                                       {"2", "Two/2", 2, "600", sound("/2.mp3")}}));
        server.bodies.insert(QStringLiteral("/2.mp3"), QByteArray(5000, 'x'));
        server.extraHeaders = "ETag: \"v1\"\r\n";
        qputenv("KONSOLOS_PODCAST_SERVER", server.address().toUtf8());
        qputenv("KONSOLOS_PODCAST_DIR", dir.path().toUtf8());

        QString one, two, file;
        {
            Podcasts p;
            p.search(QStringLiteral("lights"));
            QTRY_COMPARE_WITH_TIMEOUT(p.results().size(), 1, 3000);
            QVERIFY(server.requests.last().contains(QStringLiteral("term=lights")));

            // Looking does not follow; nothing is remembered and nothing can be downloaded.
            p.openShow(address);
            QTRY_COMPARE_WITH_TIMEOUT(p.episodes().size(), 2, 3000);
            QVERIFY(!p.loading());
            QCOMPARE(p.show().value(QStringLiteral("followed")).toBool(), false);
            two = p.episodes().at(0).toMap().value(QStringLiteral("key")).toString();
            one = p.episodes().at(1).toMap().value(QStringLiteral("key")).toString();
            p.savePosition(two, 100, 600);
            QCOMPARE(p.state(two).value(QStringLiteral("position")).toDouble(), 0.0);
            p.download(two);
            QVERIFY(p.downloading().isEmpty());

            p.follow(address);
            QCOMPARE(p.shows().size(), 1);
            QCOMPARE(p.shows().at(0).toMap().value(QStringLiteral("fresh")).toInt(), 0);
            p.savePosition(two, 100, 600);
            QCOMPARE(p.playItem(two).value(QStringLiteral("position")).toDouble(), 100.0);
            QCOMPARE(p.playItem(two).value(QStringLiteral("url")).toString(), sound("/2.mp3"));
            p.savePosition(one, 590, 600);      // near the end: heard
            QCOMPARE(p.state(one).value(QStringLiteral("done")).toBool(), true);
            QCOMPARE(p.state(one).value(QStringLiteral("position")).toDouble(), 0.0);

            p.download(two);
            QCOMPARE(p.downloading(), two);
            QTRY_VERIFY_WITH_TIMEOUT(p.downloading().isEmpty(), 3000);
            file = p.playItem(two).value(QStringLiteral("url")).toString();
            QCOMPARE(file, dir.filePath(QStringLiteral("Lights/2026-12-02 Two 2.mp3")));
            QCOMPARE(QFileInfo(file).size(), 5000);
            // The sound is not there: an error, and no half file.
            p.download(one);
            QTRY_VERIFY_WITH_TIMEOUT(!p.error().isEmpty(), 3000);
            QCOMPARE(QDir(dir.filePath(QStringLiteral("Lights"))).entryList(QDir::Files).size(), 1);
        }

        // After a restart: everything is still there, and a new episode is found. The one that
        // left the feed stays because it is on the device.
        const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                             + QStringLiteral("/konsolos/podcasts.json");
        QFile saved(data);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QJsonObject root = QJsonDocument::fromJson(saved.readAll()).object();
        saved.close();
        QJsonArray shows = root.value(QStringLiteral("shows")).toArray();
        QJsonObject show = shows.at(0).toObject();
        show.insert(QStringLiteral("checked"), QStringLiteral("2026-01-01T00:00:00Z"));
        shows.replace(0, show);
        root.insert(QStringLiteral("shows"), shows);
        QVERIFY(saved.open(QIODevice::WriteOnly));
        saved.write(QJsonDocument(root).toJson());
        saved.close();
        server.bodies.insert(QStringLiteral("/feed"), feed("Lights", {{"3", "Three", 3, "600", sound("/3.mp3")},
                                                                       {"1", "One", 1, "600", sound("/1.mp3")}}));
        Podcasts p;
        QCOMPARE(p.state(two).value(QStringLiteral("position")).toDouble(), 100.0);
        p.refresh();
        QTRY_COMPARE_WITH_TIMEOUT(p.shows().at(0).toMap().value(QStringLiteral("fresh")).toInt(), 1, 3000);
        QVERIFY(server.lastHeaders.toLower().contains("if-none-match: \"v1\""));
        const qsizetype asked = server.requests.size();
        p.refresh();                            // just checked
        QTest::qWait(50);
        QCOMPARE(server.requests.size(), asked);
        p.openShow(address);
        QCOMPARE(p.episodes().size(), 3);
        QCOMPARE(p.shows().at(0).toMap().value(QStringLiteral("fresh")).toInt(), 0);
        QCOMPARE(p.playItem(two).value(QStringLiteral("url")).toString(), file);

        QCOMPARE(p.downloadCount(address), 1);
        p.unfollow(address);
        QVERIFY(!QFileInfo::exists(file));
        QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("Lights"))));
        QVERIFY(p.shows().isEmpty());
        QCOMPARE(p.state(two).value(QStringLiteral("position")).toDouble(), 0.0);

        // An address that is a web page, not a feed.
        server.bodies.insert(QStringLiteral("/page"), "<html></html>");
        p.search(server.address(QStringLiteral("/page")));
        QTRY_VERIFY_WITH_TIMEOUT(!p.error().isEmpty(), 3000);
        qunsetenv("KONSOLOS_PODCAST_SERVER");
        qunsetenv("KONSOLOS_PODCAST_DIR");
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

    void staysConnected()
    {
        QTemporaryDir dir;
        FakeMpd server;
        const QString path = dir.filePath(QStringLiteral("mpd.sock"));
        QVERIFY(server.listen(path));
        MusicPlayer p;
        p.setEndpoint(path);
        p.setPingInterval(100);
        p.connectToServer();
        QTRY_VERIFY_WITH_TIMEOUT(p.connected(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(server.commands.count(QStringLiteral("ping")) >= 3, 3000);

        // The server hangs up: the page does not flicker, and commands arrive again.
        QSignalSpy connected(&p, &MusicPlayer::connectedChanged);
        for (int i = 0; i < 3; ++i) {
            server.commands.clear();
            for (QLocalSocket *s : server.findChildren<QLocalSocket *>())
                s->disconnectFromServer();
            QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("status")), 3000);
            p.next();
            QTRY_VERIFY_WITH_TIMEOUT(server.commands.contains(QStringLiteral("next")), 3000);
        }
        QTest::qWait(1700);
        QCOMPARE(connected.size(), 0);
        QVERIFY(p.connected());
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
