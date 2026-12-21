// AppController flow: play from the library, save and quit, replay the same core
// in one process, then verify the missing-BIOS path.
#include "app_controller.h"
#include "game_library.h"
#include "session.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QVariantList>
#include <QVariantMap>

#include <cstdio>
#include <functional>

#if __has_include("nes_rom.h")
#include "nes_rom.h"
#endif

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "BAŞARISIZ: %s (satır %d)\n", #c, __LINE__); return 1; } } while (0)
#define FAIL_MSG(m) do { std::fprintf(stderr, "BAŞARISIZ: %s (satır %d)\n", (m), __LINE__); return 1; } while (0)

static constexpr int kFirstRunMs = 1200;   // long enough to accrue a full second
static constexpr int kRunMs = 500;
static constexpr int kTimeoutMs = 5000;

static bool writeAll(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return file.write(bytes) == bytes.size();
}

// Minimal mapper-0 image: reset, then an endless jump. No graphics, no audio.
static QByteArray iNesImage()
{
    QByteArray prg(0x4000, char(0xEA));
    const char reset[] = { 0x78, char(0xD8), char(0xA2), char(0xFF), char(0x9A),
                           char(0x4C), 0x05, char(0x80) };
    prg.replace(0, int(sizeof(reset)), QByteArray(reset, int(sizeof(reset))));
    prg[0x3FFA] = 0x00; prg[0x3FFB] = char(0x80);   // NMI
    prg[0x3FFC] = 0x00; prg[0x3FFD] = char(0x80);   // RESET
    prg[0x3FFE] = 0x00; prg[0x3FFF] = char(0x80);   // IRQ

    QByteArray rom("NES\x1A", 4);
    rom.append(char(1));    // 16 KiB PRG
    rom.append(char(1));    // 8 KiB CHR
    rom.append(char(0));    // mapper 0, horizontal mirroring
    rom.append(char(0));
    rom.append(QByteArray(8, char(0)));
    rom.append(prg);
    rom.append(QByteArray(0x2000, char(0)));
    return rom;
}

static bool waitFor(const std::function<bool()> &done, int timeoutMs = kTimeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    while (!done()) {
        if (timer.elapsed() > timeoutMs)
            return false;
        QTest::qWait(10);
    }
    return true;
}

static QVariantMap findGame(GameLibrary *library, const QString &relPath)
{
    const QVariantList systems = library->systems();
    for (const QVariant &entry : systems) {
        const QString id = entry.toMap().value(QStringLiteral("id")).toString();
        const QVariantList list = library->games(id, QStringLiteral("all"));
        for (const QVariant &item : list) {
            const QVariantMap game = item.toMap();
            if (game.value(QStringLiteral("relPath")).toString() == relPath)
                return game;
        }
    }
    return {};
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);

    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        std::fprintf(stderr, "BAŞARISIZ: geçici dizin açılamadı\n");
        return 1;
    }

    const QString root = tmp.path();
    const QString homeDir = root + QStringLiteral("/home");
    const QString coresDir = root + QStringLiteral("/cores");
    const QString gamesDir = root + QStringLiteral("/Oyunlar");
    const QString dataDir = root + QStringLiteral("/data");
    const QString configDir = root + QStringLiteral("/config");

    if (!QDir().mkpath(homeDir) || !QDir().mkpath(coresDir)
        || !QDir().mkpath(gamesDir + QStringLiteral("/nes"))
        || !QDir().mkpath(dataDir) || !QDir().mkpath(configDir)) {
        std::fprintf(stderr, "BAŞARISIZ: test dizinleri oluşturulamadı\n");
        return 1;
    }

    qputenv("HOME", homeDir.toUtf8());
    qputenv("XDG_CONFIG_HOME", (configDir + QStringLiteral("/xdg")).toUtf8());
    qputenv("KONSOLOS_DATA_DIR", dataDir.toUtf8());
    qputenv("KONSOLOS_CONFIG_DIR", configDir.toUtf8());
    qputenv("KONSOLOS_GAMES_DIR", gamesDir.toUtf8());
    qputenv("KONSOLOS_CORE_DIRS", coresDir.toUtf8());
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    if (qEnvironmentVariableIsEmpty("KONSOLOS_AUDIO"))
        qputenv("KONSOLOS_AUDIO", "null");

    QGuiApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() < 2 || args.size() > 3) {
        std::fprintf(stderr, "kullanım: app_test <çekirdek> [oyun|@nesrom]\n");
        return 1;
    }

    const QString sourceCore = args.at(1);
    if (!QFileInfo(sourceCore).isFile()) {
        std::fprintf(stderr, "BAŞARISIZ: çekirdek bulunamadı: %s\n", qPrintable(sourceCore));
        return 1;
    }

    const QString romArg = args.size() > 2 ? args.at(2) : QString();

    QString extension;
    QString sourceRom;
    if (romArg == QStringLiteral("@nesrom")) {
        extension = QStringLiteral("nes");
        sourceRom = root + QStringLiteral("/nesrom.nes");
        if (!writeAll(sourceRom, iNesImage()))
            FAIL_MSG("NES ROM yazılamadı");
    } else if (!romArg.isEmpty()) {
        const QFileInfo romInfo(romArg);
        if (!romInfo.isFile()) {
            std::fprintf(stderr, "BAŞARISIZ: oyun bulunamadı: %s\n", qPrintable(romArg));
            return 1;
        }
        extension = romInfo.suffix().toLower();
        if (extension.isEmpty())
            FAIL_MSG("oyunun uzantısı yok");
        sourceRom = romArg;
    } else {
        extension = QStringLiteral("konsolos");
    }

    // Copy the core so the library scans a directory we own; keep "_libretro".
    const QFileInfo coreInfo(sourceCore);
    QString stem = coreInfo.completeBaseName();
    if (stem.endsWith(QStringLiteral("_libretro")))
        stem.chop(9);
    if (stem.isEmpty())
        stem = QStringLiteral("app_test");
    const QString coreBase = stem + QStringLiteral("_libretro");
    QString coreSuffix = coreInfo.suffix();
    if (coreSuffix.isEmpty())
        coreSuffix = QStringLiteral("so");

    const QString corePath = coresDir + QLatin1Char('/') + coreBase
                             + QLatin1Char('.') + coreSuffix;
    const QString infoPath = coresDir + QLatin1Char('/') + coreBase + QStringLiteral(".info");

    if (!QFile::copy(sourceCore, corePath))
        FAIL_MSG("çekirdek kopyalanamadı");

    const auto writeInfo = [&infoPath, &extension](bool withBios) {
        QByteArray info;
        info += "display_name = \"Konsolos Test\"\n";
        info += "corename = \"KonsolosTest\"\n";
        info += "systemname = \"Nintendo Entertainment System\"\n";
        info += "systemid = \"nes\"\n";
        info += "supported_extensions = \"" + extension.toUtf8() + "\"\n";
        if (withBios) {
            info += "firmware_count = 1\n";
            info += "firmware0_path = \"yok.bin\"\n";
            info += "firmware0_desc = \"Test BIOS\"\n";
            info += "firmware0_opt = \"false\"\n";
        }
        return writeAll(infoPath, info);
    };

    if (!writeInfo(false))
        FAIL_MSG("çekirdek .info yazılamadı");

    const QString relPath = QStringLiteral("nes/deneme.") + extension;
    const QString romPath = gamesDir + QLatin1Char('/') + relPath;
    if (sourceRom.isEmpty()) {
        if (!writeAll(romPath, QByteArray("konsolos")))
            FAIL_MSG("oyun dosyası yazılamadı");
    } else if (!QFile::copy(sourceRom, romPath)) {
        FAIL_MSG("oyun dosyası kopyalanamadı");
    }

    AppController controller(true);
    GameLibrary *library = controller.library();
    library->refresh();

    QVariantMap game = findGame(library, relPath);
    CHECK(!game.isEmpty());

    // 1. First session.
    CHECK(controller.play(game));
    CHECK(controller.session() != nullptr);
    QTest::qWait(kFirstRunMs);
    CHECK(controller.session() != nullptr);

    // 2. Save and quit; the library must remember the session.
    Session *session = controller.session();
    CHECK(session != nullptr);
    session->saveAndQuit();
    if (!waitFor([&] { return controller.session() == nullptr; }))
        FAIL_MSG("oturum kapanmadı (5 sn)");

    game = findGame(library, relPath);
    CHECK(!game.isEmpty());
    CHECK(game.value(QStringLiteral("hasAutoState")).toBool());
    CHECK(game.value(QStringLiteral("playSeconds")).toInt() >= 0);
    CHECK(game.value(QStringLiteral("lastPlayed")).toDateTime().isValid());

    // 3. Same core again, resuming the automatic state (dlclose + dlopen).
    CHECK(controller.play(game, true));
    CHECK(controller.session() != nullptr);
    QTest::qWait(kRunMs);
    CHECK(controller.session() != nullptr);
    controller.session()->saveAndQuit();
    if (!waitFor([&] { return controller.session() == nullptr; }))
        FAIL_MSG("ikinci oturum kapanmadı (5 sn)");

    // 4. Third session, fresh start.
    game = findGame(library, relPath);
    CHECK(!game.isEmpty());
    CHECK(controller.play(game));
    CHECK(controller.session() != nullptr);
    QTest::qWait(kRunMs);
    CHECK(controller.session() != nullptr);
    controller.session()->saveAndQuit();
    if (!waitFor([&] { return controller.session() == nullptr; }))
        FAIL_MSG("üçüncü oturum kapanmadı (5 sn)");

    // 5. Sürüm uyuşmazlığı: otomatik durum yedeklenir, oyun normal açılır.
    const QString autoDir = dataDir + QStringLiteral("/states/nes/deneme");
    {
        QFile metaFile(autoDir + QStringLiteral("/auto.json"));
        CHECK(metaFile.open(QIODevice::ReadOnly));
        QJsonObject meta = QJsonDocument::fromJson(metaFile.readAll()).object();
        metaFile.close();
        meta.insert(QStringLiteral("coreVersion"), QStringLiteral("eski"));
        CHECK(metaFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
        metaFile.write(QJsonDocument(meta).toJson(QJsonDocument::Compact));
        metaFile.close();
    }

    game = findGame(library, relPath);
    CHECK(!game.isEmpty());
    CHECK(controller.play(game, true));
    CHECK(controller.session() != nullptr);
    CHECK(controller.lastError().contains(QStringLiteral("yedeği saklandı")));
    const QStringList backups = QDir(autoDir).entryList(
        {QStringLiteral("auto-yedek-*.state")}, QDir::Files, QDir::Name);
    CHECK(backups.size() == 1);
    CHECK(!QFileInfo::exists(autoDir + QStringLiteral("/auto.state")));
    QTest::qWait(kRunMs);
    controller.session()->saveAndQuit();
    if (!waitFor([&] { return controller.session() == nullptr; }))
        FAIL_MSG("yedekli oturum kapanmadı (5 sn)");

    // 6. Required firmware that does not exist blocks the game.
    CHECK(writeInfo(true));
    library->refresh();
    game = findGame(library, relPath);
    CHECK(!game.isEmpty());
    CHECK(game.value(QStringLiteral("missingBios")).toStringList()
              .contains(QStringLiteral("yok.bin")));
    CHECK(!controller.play(game));
    CHECK(controller.session() == nullptr);
    CHECK(controller.lastError().contains(QStringLiteral("yok.bin")));

    std::printf("app_test: tamam\n");
    return 0;
}
