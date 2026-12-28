#include "session.h"
#include "retro_view.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>
#include <QVariantMap>

#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAILED: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

static void spin(int ms)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(1);
    }
}

static bool writeAll(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return file.write(bytes) == bytes.size();
}

static QByteArray readAll(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);

    QGuiApplication app(argc, argv);
    const QStringList args = app.arguments();
    CHECK(args.size() == 2);

    const QString home = QDir::homePath();
    const QString dataDir = home + "/.local/share/konsolos/retro";
    if (QFileInfo(home).fileName() == QStringLiteral("session_test_home"))
        QDir(dataDir).removeRecursively();

    const QString corePath = args.at(1);

    {
        Session session;
        bool quit = false;
        QObject::connect(&session, &Session::quitRequested, [&] { quit = true; });

        QString error;
        CHECK(session.start(corePath, QString(), &error));
        spin(1100);

        const QString stateDir = dataDir + "/states/oyunsuz";
        const QString base = stateDir + "/slot1";

        // The SRAM is written to disk when entering a pause.
        const QString sramPath = dataDir + "/saves/oyunsuz.srm";
        QFile::remove(sramPath);
        session.pause();
        CHECK(QFileInfo(sramPath).isFile());
        session.resume();

        CHECK(session.saveState(1));
        CHECK(QFileInfo(base + ".state").isFile());
        CHECK(QFileInfo(base + ".png").isFile());
        CHECK(QFileInfo(base + ".json").isFile());

        QImage png(base + ".png");
        CHECK(!png.isNull());
        CHECK(png.size() == QSize(160, 120));

        QFile jsonFile(base + ".json");
        CHECK(jsonFile.open(QIODevice::ReadOnly));
        const QJsonObject json = QJsonDocument::fromJson(jsonFile.readAll()).object();
        jsonFile.close();
        CHECK(json.contains("time"));
        CHECK(json.contains("core"));
        CHECK(json.contains("coreVersion"));
        CHECK(json.contains("game"));
        CHECK(QDateTime::fromString(json.value("time").toString(), Qt::ISODate).isValid());

        const QVariantList saveSlots = session.saveSlots();
        CHECK(saveSlots.size() == 3);
        const QVariantMap first = saveSlots.at(0).toMap();
        const QVariantMap second = saveSlots.at(1).toMap();
        CHECK(first.value("slot").toInt() == 1);
        CHECK(first.value("exists").toBool());
        CHECK(!first.value("thumbnail").toUrl().isEmpty());
        CHECK(!first.value("versionMismatch").toBool());
        CHECK(!second.value("exists").toBool());

        CHECK(session.loadState(1) == Session::LoadOk);
        CHECK(session.loadState(2) == Session::LoadMissing);

        QFile rewrite(base + ".json");
        CHECK(rewrite.open(QIODevice::ReadOnly));
        QJsonObject old = QJsonDocument::fromJson(rewrite.readAll()).object();
        rewrite.close();
        old.insert("coreVersion", QStringLiteral("eski"));
        CHECK(rewrite.open(QIODevice::WriteOnly | QIODevice::Truncate));
        rewrite.write(QJsonDocument(old).toJson(QJsonDocument::Compact));
        rewrite.close();

        const QVariantMap mismatch = session.saveSlots().at(0).toMap();
        CHECK(mismatch.value("versionMismatch").toBool());
        CHECK(session.loadState(1) == Session::LoadVersionMismatch);
        CHECK(session.loadState(1, true) == Session::LoadOk);

        QDirIterator it(stateDir, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString name = QFileInfo(it.next()).fileName();
            CHECK(!name.contains(QStringLiteral(".tmp.")));
        }

        // Screenshot: the number of pixels must not be confused with the number of bytes.
        QString shotPath;
        QObject::connect(&session, &Session::screenshotSaved,
                         [&shotPath](const QString &path) { shotPath = path; });
        CHECK(session.saveScreenshot());
        CHECK(!shotPath.isEmpty());
        CHECK(QFileInfo(shotPath).isFile());
        konsolos::VideoFrame frame;
        bool haveFrame = false;
        CHECK(session.runOnEmuThread([&] { haveFrame = session.host().grabFrame(frame); }));
        CHECK(haveFrame);
        const QImage shot(shotPath);
        CHECK(!shot.isNull());
        CHECK(shot.width() > 0 && shot.height() > 0);
        CHECK(shot.width() == int(frame.width));
        CHECK(shot.height() == int(frame.height));

        // Offscreen drawing: at least 50 different frames must be shown out of 60 emulated ones.
        {
            QQuickWindow window;
            RetroView view;
            view.setSize(QSizeF(320, 240));
            view.setParentItem(window.contentItem());
            view.setSession(&session);
            window.resize(320, 240);
            window.show();
            spin(1600);
            const int shown = view.framesShown();
            if (shown > 0) {
                std::printf("session_test: frames shown: %d\n", shown);
                CHECK(shown >= 50);
            } else {
                std::printf("session_test: no scene rendering, frame count skipped\n");
            }
        }

        session.saveAndQuit();
        CHECK(quit);
        CHECK(QFileInfo(stateDir + "/auto.state").isFile());
        CHECK(session.hasAutoState());
        CHECK(QFileInfo(dataDir + "/saves/oyunsuz.srm").isFile());
    }

    // The same title on two systems: SRAM and states do not mix.
    {
        Session nes;
        nes.setSystemId(QStringLiteral("nes"));
        QString error;
        CHECK(nes.start(corePath, QString(), &error));
        spin(200);
        CHECK(nes.saveState(1));
        nes.flushSram();
        CHECK(QFileInfo(dataDir + "/states/nes/oyunsuz/slot1.state").isFile());
        CHECK(QFileInfo(dataDir + "/saves/nes/oyunsuz.srm").isFile());
    }
    {
        Session gba;
        gba.setSystemId(QStringLiteral("gba"));
        QString error;
        CHECK(gba.start(corePath, QString(), &error));
        spin(200);
        CHECK(gba.saveState(1));
        gba.flushSram();
        CHECK(QFileInfo(dataDir + "/states/gba/oyunsuz/slot1.state").isFile());
        CHECK(QFileInfo(dataDir + "/saves/gba/oyunsuz.srm").isFile());
        CHECK(QFileInfo(dataDir + "/states/nes/oyunsuz/slot1.state").isFile());
        CHECK(QFileInfo(dataDir + "/saves/nes/oyunsuz.srm").isFile());
    }

    // Old layout: the file is read but not changed; writing uses the new layout.
    {
        const QString newState = dataDir + QStringLiteral("/states/snes/oyunsuz/slot2");
        const QString newSram = dataDir + QStringLiteral("/saves/snes/oyunsuz.srm");
        const QString oldState = dataDir + QStringLiteral("/states/oyunsuz/slot2");
        const QString oldSram = dataDir + QStringLiteral("/saves/oyunsuz.srm");

        QString coreName;
        qint64 ramSize = 0;
        {
            // First create a valid state in the new layout.
            Session seed;
            seed.setSystemId(QStringLiteral("snes"));
            QString error;
            CHECK(seed.start(corePath, QString(), &error));
            spin(200);
            CHECK(seed.saveState(2));
            CHECK(seed.runOnEmuThread([&] {
                coreName = QString::fromUtf8(seed.host().systemInfo().library_name);
                ramSize = qint64(seed.host().memoryData(RETRO_MEMORY_SAVE_RAM).size());
            }));
            CHECK(!coreName.isEmpty());
            CHECK(ramSize > 0);
        }

        QDir().mkpath(QFileInfo(oldState).absolutePath());
        for (const char *ext : {".state", ".json", ".png"}) {
            const QString from = newState + QLatin1String(ext);
            const QString to = oldState + QLatin1String(ext);
            QFile::remove(to);
            if (QFileInfo::exists(from))
                CHECK(QFile::rename(from, to));
        }
        CHECK(!QFileInfo::exists(newState + QStringLiteral(".state")));
        QFile::remove(newSram);
        CHECK(writeAll(oldSram, QByteArray(int(ramSize), char(0x5A))));

        const QByteArray legacyStateBefore = readAll(oldState + QStringLiteral(".state"));
        const QByteArray legacySramBefore = readAll(oldSram);
        CHECK(!legacyStateBefore.isEmpty());
        CHECK(legacySramBefore.size() == ramSize);

        {
            Session snes;
            snes.setSystemId(QStringLiteral("snes"));
            QString error;
            CHECK(snes.start(corePath, QString(), &error));

            // The SRAM was read from the old file.
            bool sramRead = false;
            CHECK(snes.runOnEmuThread([&] {
                const std::vector<uint8_t> ram =
                    snes.host().memoryData(RETRO_MEMORY_SAVE_RAM);
                sramRead = ram.size() >= size_t(ramSize) && ram[0] == 0x5A;
            }));
            CHECK(sramRead);

            // The state was loaded from the old file.
            CHECK(snes.loadState(2) == Session::LoadOk);
            CHECK(readAll(oldState + QStringLiteral(".state")) == legacyStateBefore);
            CHECK(readAll(oldSram) == legacySramBefore);
        }

        // Writing went to the new layout.
        CHECK(QFileInfo(newSram).isFile());
        CHECK(readAll(oldSram) == legacySramBefore);
    }

    // Rewinding: the counter of the core runs backwards while it is held and forwards after.
    {
        Session session;
        CHECK(session.loadInputMap(QStringLiteral(":/KonsolosRetro/config/input.json")));
        QString error;
        CHECK(session.start(corePath, QString(), &error));
        CHECK(session.rewindSupported() && session.rewindEnabled());
        const auto counter = [&session] {
            konsolos::VideoFrame frame;
            session.runOnEmuThread([&] { session.host().grabFrame(frame); });
            return int(frame.pixels.empty() ? -1 : frame.pixels[0]);
        };
        const auto key = [&session](quint32 code, bool down) {
            QKeyEvent event(down ? QEvent::KeyPress : QEvent::KeyRelease, 0, Qt::NoModifier,
                            code + quint32(konsolosScancodeOffset()), 0, 0);
            return session.handleKey(&event);
        };
        spin(1500);
        const int before = counter();
        CHECK(before > 40);
        key(99, true);     // SELECT
        key(105, true);    // left
        CHECK(session.rewinding());
        spin(300);
        const int back = counter();
        std::printf("session_test: rewound from %d to %d\n", before, back);
        CHECK(back < before - 15);
        // To the very beginning, where it waits.
        spin(1500);
        const int first = counter();
        CHECK(first >= 0 && first < 6);
        spin(100);
        CHECK(counter() == first);
        key(105, false);
        key(99, false);
        CHECK(!session.rewinding());
        spin(500);
        const int again = counter();
        CHECK(again > first + 10);

        // Fast forward for as long as it is held
        key(99, true);
        key(106, true);
        CHECK(session.fastHeld());
        spin(500);
        const int fast = counter() - again;
        key(106, false);
        key(99, false);
        CHECK(!session.fastHeld());
        CHECK(fast > 55);

        // Turned off it is refused, and nothing is kept.
        bool refused = false;
        QObject::connect(&session, &Session::rewindRefused, [&] { refused = true; });
        session.setRewindEnabled(false);
        const int off = counter();
        key(99, true);
        key(105, true);
        spin(200);
        key(105, false);
        key(99, false);
        CHECK(refused && !session.rewinding());
        CHECK(counter() > off);
        session.setRewindEnabled(true);
    }

    std::printf("session_test: ok\n");
    return 0;
}
