// Library test: scanning for cores, order of systems, list of games, favourites,
// play records, counting states, choosing covers, names of new systems, and hiding
// the helper files of a cue or m3u.
#include "game_library.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>

#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAILED: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

static bool writeAll(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return file.write(bytes) == bytes.size();
}

static bool addCore(const QString &dir, const QString &base, const QByteArray &info)
{
    const bool so = writeAll(dir + QLatin1Char('/') + base + QStringLiteral(".so"), QByteArray());
    const bool meta = writeAll(dir + QLatin1Char('/') + base + QStringLiteral(".info"), info);
    return so && meta;
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);

    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    qputenv("HOME", tmp.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", (tmp.path() + QStringLiteral("/config")).toUtf8());

    const QString configDir = tmp.path() + QStringLiteral("/config-dir");
    qputenv("KONSOLOS_CONFIG_DIR", configDir.toUtf8());
    QCoreApplication app(argc, argv);

    const QString root = tmp.path();
    const QString cores = root + QStringLiteral("/cores");
    const QString games = root + QStringLiteral("/games");
    const QString data = root + QStringLiteral("/data");

    const QByteArray fceummInfo = R"INFO(display_name = "Nintendo - NES / Famicom (FCEUmm)"
corename = "FCEUmm"
systemname = "Nintendo Entertainment System"
systemid = "nes"
supported_extensions = "fds|nes|unf|unif"
)INFO";

    const QByteArray mgbaInfo = R"INFO(display_name = "Nintendo - Game Boy Advance (mGBA)"
corename = "mGBA"
systemname = "Game Boy Advance"
systemid = "gba"
supported_extensions = "gb|gbc|gba"
firmware_count = 1
firmware0_path = "gba_bios.bin"
firmware0_desc = "Game Boy Advance BIOS"
firmware0_opt = "true"
)INFO";

    const QByteArray gpspInfo = R"INFO(display_name = "Nintendo - Game Boy Advance (gpSP)"
corename = "gpSP"
systemname = "Game Boy Advance"
systemid = "gba"
supported_extensions = "gba|bin"
firmware_count = 1
firmware0_path = "gba_bios.bin"
firmware0_desc = "Game Boy Advance BIOS"
firmware0_opt = "false"
)INFO";

    CHECK(addCore(cores, QStringLiteral("fceumm_libretro"), fceummInfo));
    CHECK(addCore(cores, QStringLiteral("mgba_libretro"), mgbaInfo));
    CHECK(addCore(cores, QStringLiteral("gpsp_libretro"), gpspInfo));

    CHECK(writeAll(games + QStringLiteral("/nes/a.nes"), QByteArray()));
    CHECK(writeAll(games + QStringLiteral("/nes/b.NES"), QByteArray()));
    CHECK(writeAll(games + QStringLiteral("/nes/readme.txt"), QByteArray()));
    CHECK(writeAll(games + QStringLiteral("/gba/Gece Rallisi.gba"), QByteArray()));
    CHECK(writeAll(games + QStringLiteral("/gba/") + QStringLiteral("Çay.gba"), QByteArray()));
    CHECK(QDir().mkpath(games + QStringLiteral("/snes")));

    qputenv("KONSOLOS_CORE_DIRS", cores.toUtf8());
    qputenv("KONSOLOS_GAMES_DIR", games.toUtf8());
    qputenv("KONSOLOS_DATA_DIR", data.toUtf8());

    GameLibrary library;
    library.refresh();

    // Systems: those with games first, empty ones after them
    QVariantList systems = library.systems();
    CHECK(systems.size() == 3);
    CHECK(systems.at(0).toMap().value(QStringLiteral("id")).toString() == QStringLiteral("nes"));
    CHECK(systems.at(1).toMap().value(QStringLiteral("id")).toString() == QStringLiteral("gba"));
    CHECK(systems.at(2).toMap().value(QStringLiteral("id")).toString() == QStringLiteral("snes"));
    CHECK(systems.at(0).toMap().value(QStringLiteral("name")).toString() == QStringLiteral("NES"));
    CHECK(systems.at(0).toMap().value(QStringLiteral("gameCount")).toInt() == 2);
    CHECK(systems.at(1).toMap().value(QStringLiteral("gameCount")).toInt() == 2);
    CHECK(systems.at(2).toMap().value(QStringLiteral("gameCount")).toInt() == 0);
    CHECK(systems.at(0).toMap().value(QStringLiteral("scaleText")).toString()
          == QStringLiteral("2× ölçek · 512×480"));
    CHECK(systems.at(1).toMap().value(QStringLiteral("scaleText")).toString()
          == QStringLiteral("2× ölçek · 480×320"));
    CHECK(systems.at(2).toMap().value(QStringLiteral("scaleText")).toString()
          == QStringLiteral("2× ölçek · 512×448"));
    CHECK(library.totalGames() == 4);

    // NES: a readme is ignored, an upper-case extension is accepted
    QVariantList nes = library.games(QStringLiteral("nes"), QStringLiteral("all"));
    CHECK(nes.size() == 2);
    QVariantMap first = nes.at(0).toMap();
    CHECK(first.value(QStringLiteral("title")).toString() == QStringLiteral("a"));
    CHECK(nes.at(1).toMap().value(QStringLiteral("title")).toString() == QStringLiteral("b"));
    CHECK(first.value(QStringLiteral("relPath")).toString() == QStringLiteral("nes/a.nes"));
    CHECK(first.value(QStringLiteral("coreName")).toString() == QStringLiteral("FCEUmm"));
    CHECK(first.value(QStringLiteral("missingBios")).toStringList().isEmpty());
    CHECK(first.value(QStringLiteral("cover")).toUrl().isEmpty());
    CHECK(first.value(QStringLiteral("stateCount")).toInt() == 0);
    CHECK(!first.value(QStringLiteral("hasAutoState")).toBool());
    CHECK(!first.value(QStringLiteral("lastPlayed")).toDateTime().isValid());
    CHECK(QFileInfo(first.value(QStringLiteral("path")).toString()).canonicalFilePath()
          == QFileInfo(games + QStringLiteral("/nes/a.nes")).canonicalFilePath());

    // GBA: Turkish sort order and the first matching core (gpSP, BIOS required)
    QVariantList gba = library.games(QStringLiteral("gba"), QStringLiteral("all"));
    CHECK(gba.size() == 2);
    CHECK(gba.at(0).toMap().value(QStringLiteral("title")).toString() == QStringLiteral("Çay"));
    CHECK(gba.at(1).toMap().value(QStringLiteral("title")).toString()
          == QStringLiteral("Gece Rallisi"));
    CHECK(gba.at(0).toMap().value(QStringLiteral("coreName")).toString() == QStringLiteral("gpSP"));
    const QStringList bios = gba.at(0).toMap().value(QStringLiteral("missingBios")).toStringList();
    CHECK(bios.size() == 1 && bios.at(0) == QStringLiteral("gba_bios.bin"));

    // Preference in cores.json: mGBA (BIOS optional)
    const QString configPath = configDir + QStringLiteral("/cores.json");
    QJsonObject preference;
    preference.insert(QStringLiteral("gba"), QStringLiteral("mgba_libretro"));
    CHECK(writeAll(configPath, QJsonDocument(preference).toJson(QJsonDocument::Compact)));
    library.refresh();
    gba = library.games(QStringLiteral("gba"), QStringLiteral("all"));
    CHECK(gba.size() == 2);
    CHECK(gba.at(0).toMap().value(QStringLiteral("coreName")).toString() == QStringLiteral("mGBA"));
    CHECK(gba.at(0).toMap().value(QStringLiteral("missingBios")).toStringList().isEmpty());

    // Favourite: changes, shows in the list, persists in a new instance
    CHECK(library.toggleFavorite(QStringLiteral("gba/Gece Rallisi.gba")));
    QVariantList fav = library.games(QStringLiteral("gba"), QStringLiteral("fav"));
    CHECK(fav.size() == 1);
    CHECK(fav.at(0).toMap().value(QStringLiteral("title")).toString()
          == QStringLiteral("Gece Rallisi"));
    CHECK(library.systems().at(1).toMap().value(QStringLiteral("favoriteCount")).toInt() == 1);
    // What to do about late Bluetooth sound is kept per game, also for one never played
    CHECK(library.bluetoothSound(QStringLiteral("gba/Demir Kule.gba")).isEmpty());
    library.setBluetoothSound(QStringLiteral("gba/Demir Kule.gba"), QStringLiteral("speaker"));
    {
        GameLibrary reopen;
        reopen.refresh();
        CHECK(reopen.bluetoothSound(QStringLiteral("gba/Demir Kule.gba")) == QStringLiteral("speaker"));
        CHECK(reopen.bluetoothSound(QStringLiteral("gba/Gece Rallisi.gba")).isEmpty());
        QVariantList persisted = reopen.games(QStringLiteral("gba"), QStringLiteral("fav"));
        CHECK(persisted.size() == 1);
        CHECK(persisted.at(0).toMap().value(QStringLiteral("title")).toString()
              == QStringLiteral("Gece Rallisi"));
    }

    // Play record
    library.recordPlay(QStringLiteral("nes/a.nes"), 90);
    QVariantList recent = library.games(QStringLiteral("nes"), QStringLiteral("recent"));
    CHECK(recent.size() == 1);
    CHECK(recent.at(0).toMap().value(QStringLiteral("title")).toString() == QStringLiteral("a"));
    CHECK(recent.at(0).toMap().value(QStringLiteral("playSeconds")).toInt() == 90);
    CHECK(recent.at(0).toMap().value(QStringLiteral("lastPlayed")).toDateTime().isValid());

    // Without an automatic state the "continue" card is empty
    CHECK(library.continueGame().isEmpty());

    // The state folder contains the system id: states/<system>/<title>
    const QString stateDir = data + QStringLiteral("/states/nes/a");
    CHECK(writeAll(stateDir + QStringLiteral("/auto.state"), QByteArray("x")));
    CHECK(writeAll(stateDir + QStringLiteral("/auto.json"),
                   QByteArray("{\"time\":\"2024-05-01T10:00:00\"}")));
    library.refresh();
    QVariantMap resume = library.continueGame();
    CHECK(!resume.isEmpty());
    CHECK(resume.value(QStringLiteral("title")).toString() == QStringLiteral("a"));
    CHECK(resume.value(QStringLiteral("hasAutoState")).toBool());
    CHECK(resume.value(QStringLiteral("autoTime")).toDateTime().toString(Qt::ISODate)
          == QStringLiteral("2024-05-01T10:00:00"));

    // Slot states
    CHECK(writeAll(stateDir + QStringLiteral("/slot1.state"), QByteArray("x")));
    CHECK(writeAll(stateDir + QStringLiteral("/slot3.state"), QByteArray("x")));
    library.refresh();
    nes = library.games(QStringLiteral("nes"), QStringLiteral("all"));
    CHECK(nes.size() == 2);
    CHECK(nes.at(0).toMap().value(QStringLiteral("stateCount")).toInt() == 2);
    CHECK(nes.at(0).toMap().value(QStringLiteral("hasAutoState")).toBool());
    CHECK(nes.at(0).toMap().value(QStringLiteral("cover")).toUrl().isEmpty());

    // The same title on different systems is kept apart.
    CHECK(writeAll(data + QStringLiteral("/states/nes/b/slot1.state"), QByteArray("x")));
    CHECK(writeAll(data + QStringLiteral("/states/gba/Gece Rallisi/slot2.state"),
                   QByteArray("x")));
    library.refresh();
    nes = library.games(QStringLiteral("nes"), QStringLiteral("all"));
    CHECK(nes.size() == 2);
    CHECK(nes.at(1).toMap().value(QStringLiteral("stateCount")).toInt() == 1);
    gba = library.games(QStringLiteral("gba"), QStringLiteral("all"));
    CHECK(gba.size() == 2);
    CHECK(gba.at(1).toMap().value(QStringLiteral("stateCount")).toInt() == 1);

    // Old layout: only a state whose core name matches counts.
    CHECK(writeAll(data + QStringLiteral("/states/a/slot2.state"), QByteArray("x")));
    CHECK(writeAll(data + QStringLiteral("/states/a/slot2.json"),
                   QByteArray("{\"core\":\"Başka\"}")));
    library.refresh();
    nes = library.games(QStringLiteral("nes"), QStringLiteral("all"));
    CHECK(nes.at(0).toMap().value(QStringLiteral("stateCount")).toInt() == 2);
    CHECK(writeAll(data + QStringLiteral("/states/a/slot2.json"),
                   QByteArray("{\"core\":\"FCEUmm\"}")));
    library.refresh();
    nes = library.games(QStringLiteral("nes"), QStringLiteral("all"));
    CHECK(nes.at(0).toMap().value(QStringLiteral("stateCount")).toInt() == 3);

    // Cover: auto.png, then covers/<title>.png, then the earlier kapaklar/<title>.png
    CHECK(writeAll(stateDir + QStringLiteral("/auto.png"), QByteArray("x")));
    CHECK(writeAll(games + QStringLiteral("/nes/kapaklar/b.png"), QByteArray("x")));
    library.refresh();
    nes = library.games(QStringLiteral("nes"), QStringLiteral("all"));
    CHECK(nes.at(0).toMap().value(QStringLiteral("cover")).toUrl().toLocalFile()
          == stateDir + QStringLiteral("/auto.png"));
    CHECK(nes.at(1).toMap().value(QStringLiteral("cover")).toUrl().toLocalFile()
          == games + QStringLiteral("/nes/kapaklar/b.png"));
    CHECK(writeAll(games + QStringLiteral("/nes/covers/b.png"), QByteArray("x")));
    library.refresh();
    nes = library.games(QStringLiteral("nes"), QStringLiteral("all"));
    CHECK(nes.at(1).toMap().value(QStringLiteral("cover")).toUrl().toLocalFile()
          == games + QStringLiteral("/nes/covers/b.png"));

    // New system folders: the name is decoded from UTF-8 and the scale text is right
    CHECK(writeAll(games + QStringLiteral("/pokemini/Pikachu.min"), QByteArray()));
    CHECK(QDir().mkpath(games + QStringLiteral("/vb")));
    CHECK(QDir().mkpath(games + QStringLiteral("/lynx")));
    library.refresh();

    const QVariantList allSystems = library.systems();
    auto findSystem = [&allSystems](const QString &id) {
        for (const QVariant &entry : allSystems) {
            const QVariantMap map = entry.toMap();
            if (map.value(QStringLiteral("id")).toString() == id)
                return map;
        }
        return QVariantMap();
    };

    const QVariantMap mini = findSystem(QStringLiteral("pokemini"));
    CHECK(!mini.isEmpty());
    CHECK(mini.value(QStringLiteral("name")).toString() == QStringLiteral("Pokémon Mini"));
    CHECK(mini.value(QStringLiteral("scaleText")).toString()
          == QStringLiteral("6× ölçek · 576×384"));

    const QVariantMap vb = findSystem(QStringLiteral("vb"));
    CHECK(!vb.isEmpty());
    CHECK(vb.value(QStringLiteral("name")).toString() == QStringLiteral("Virtual Boy"));
    CHECK(vb.value(QStringLiteral("gameCount")).toInt() == 0);
    CHECK(vb.value(QStringLiteral("scaleText")).toString()
          == QStringLiteral("1× ölçek · 384×224"));

    const QVariantMap lynx = findSystem(QStringLiteral("lynx"));
    CHECK(!lynx.isEmpty());
    CHECK(lynx.value(QStringLiteral("name")).toString() == QStringLiteral("Atari Lynx"));
    CHECK(lynx.value(QStringLiteral("scaleText")).toString()
          == QStringLiteral("4× ölçek · 640×408"));

    // Disc sets: files belonging to a cue or m3u are not separate games
    const QByteArray psxInfo = R"INFO(display_name = "Sony - PlayStation (PCSX ReARMed)"
corename = "PCSX ReARMed"
systemname = "Sony PlayStation"
systemid = "psx"
supported_extensions = "cue|m3u|bin|iso"
)INFO";
    CHECK(addCore(cores, QStringLiteral("pcsx_libretro"), psxInfo));

    CHECK(writeAll(games + QStringLiteral("/psx/oyun.cue"),
                   QByteArray("FILE \"oyun.bin\" BINARY\n  TRACK 01 MODE2/2352\n")));
    CHECK(writeAll(games + QStringLiteral("/psx/oyun.bin"), QByteArray()));
    CHECK(writeAll(games + QStringLiteral("/psx/diska.cue"),
                   QByteArray("FILE \"parca.bin\" BINARY\n")));
    CHECK(writeAll(games + QStringLiteral("/psx/DISKA.bin"), QByteArray()));
    CHECK(writeAll(games + QStringLiteral("/psx/set.m3u"),
                   QByteArray("diska.cue\noyun.cue\n")));
    CHECK(writeAll(games + QStringLiteral("/psx/tekil.bin"), QByteArray()));
    // 64 KB limit: a FILE line beyond it is not read
    QByteArray bigCue;
    for (int i = 0; i < 5000; ++i)
        bigCue += "; dolgu satiri\n";
    bigCue += "FILE \"buyuk.bin\" BINARY\n";
    CHECK(writeAll(games + QStringLiteral("/psx/buyuk.cue"), bigCue));
    CHECK(writeAll(games + QStringLiteral("/psx/buyuk.bin"), QByteArray()));
    library.refresh();

    const QVariantList psx = library.games(QStringLiteral("psx"), QStringLiteral("all"));
    QStringList titles;
    for (const QVariant &entry : psx)
        titles.append(entry.toMap().value(QStringLiteral("title")).toString());
    CHECK(titles.contains(QStringLiteral("set")));
    CHECK(titles.contains(QStringLiteral("tekil")));
    CHECK(titles.contains(QStringLiteral("buyuk")));   // beyond the limit, so not hidden
    CHECK(!titles.contains(QStringLiteral("oyun")));
    CHECK(!titles.contains(QStringLiteral("diska")));
    CHECK(!titles.contains(QStringLiteral("parca")));
    CHECK(psx.size() == 3);

    // Without KONSOLOS_GAMES_DIR: ~/Games, or ~/Oyunlar where that already exists.
    qunsetenv("KONSOLOS_GAMES_DIR");
    const QString home = QDir::homePath();
    CHECK(writeAll(home + QStringLiteral("/Games/nes/new.nes"), QByteArray("x")));
    {
        GameLibrary byDefault;
        byDefault.refresh();
        CHECK(byDefault.games(QStringLiteral("nes"), QStringLiteral("all")).size() == 1);
    }
    CHECK(writeAll(home + QStringLiteral("/Oyunlar/nes/old1.nes"), QByteArray("x")));
    CHECK(writeAll(home + QStringLiteral("/Oyunlar/nes/old2.nes"), QByteArray("x")));
    {
        GameLibrary byDefault;
        byDefault.refresh();
        CHECK(byDefault.games(QStringLiteral("nes"), QStringLiteral("all")).size() == 2);
    }

    std::printf("library_test: ok\n");
    return 0;
}
