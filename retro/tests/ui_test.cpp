// End-to-end keyboard navigation through the real library screens (offscreen).
#include "app_controller.h"
#include "game_library.h"
#include "session.h"
#include "ui_setup.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QVariantList>
#include <QVariantMap>

#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAILED: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)
#define FAIL_MSG(m) do { std::fprintf(stderr, "FAILED: %s (line %d)\n", (m), __LINE__); return 1; } while (0)

static constexpr int kTimeoutMs = 3000;

static bool writeAll(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return file.write(bytes) == bytes.size();
}

static QObject *findObject(QObject *root, const QString &name)
{
    if (!root)
        return nullptr;
    if (root->objectName() == name)
        return root;
    const QObjectList children = root->children();
    for (QObject *child : children) {
        if (QObject *hit = findObject(child, name))
            return hit;
    }
    return nullptr;
}

static bool isShown(QObject *object)
{
    auto *item = qobject_cast<QQuickItem *>(object);
    return item && item->isVisible();
}

static QVariantMap findGame(GameLibrary *library, const QString &relPath)
{
    const QVariantList systems = library->systems();
    for (const QVariant &entry : systems) {
        const QString id = entry.toMap().value(QStringLiteral("id")).toString();
        const QVariantList games = library->games(id, QStringLiteral("all"));
        for (const QVariant &item : games) {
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
    if (!tmp.isValid())
        FAIL_MSG("could not open a temporary folder");

    const QString rootDir = tmp.path();
    const QString homeDir = rootDir + QStringLiteral("/home");
    const QString coresDir = rootDir + QStringLiteral("/cores");
    const QString gamesDir = rootDir + QStringLiteral("/Oyunlar");
    const QString dataDir = rootDir + QStringLiteral("/data");
    const QString configDir = rootDir + QStringLiteral("/config");

    if (!QDir().mkpath(homeDir) || !QDir().mkpath(coresDir)
        || !QDir().mkpath(gamesDir + QStringLiteral("/nes"))
        || !QDir().mkpath(gamesDir + QStringLiteral("/gba"))
        || !QDir().mkpath(dataDir) || !QDir().mkpath(configDir)) {
        FAIL_MSG("could not create the test folders");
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
    app.setApplicationName(QStringLiteral("konsolos-retro"));

    const QStringList args = app.arguments();
    if (args.size() < 2)
        FAIL_MSG("usage: ui_test <core>");

    const QString sourceCore = args.at(1);
    if (!QFileInfo(sourceCore).isFile())
        FAIL_MSG("core not found");

    // Copy the core into a directory we own; the library scans that directory.
    const QFileInfo coreInfo(sourceCore);
    QString stem = coreInfo.completeBaseName();
    if (stem.endsWith(QStringLiteral("_libretro")))
        stem.chop(9);
    if (stem.isEmpty())
        stem = QStringLiteral("ui_test");
    const QString coreBase = stem + QStringLiteral("_libretro");
    QString coreSuffix = coreInfo.suffix();
    if (coreSuffix.isEmpty())
        coreSuffix = QStringLiteral("so");

    const QString corePath = coresDir + QLatin1Char('/') + coreBase
                             + QLatin1Char('.') + coreSuffix;
    const QString infoPath = coresDir + QLatin1Char('/') + coreBase + QStringLiteral(".info");

    if (!QFile::copy(sourceCore, corePath))
        FAIL_MSG("could not copy the core");

    QByteArray info;
    info += "display_name = \"Konsolos Test\"\n";
    info += "corename = \"KonsolosTest\"\n";
    info += "systemname = \"Nintendo Entertainment System\"\n";
    info += "systemid = \"nes\"\n";
    info += "supported_extensions = \"konsolos\"\n";
    if (!writeAll(infoPath, info))
        FAIL_MSG("could not write the core .info");

    if (!writeAll(gamesDir + QStringLiteral("/nes/alfa.konsolos"), QByteArray("konsolos"))
        || !writeAll(gamesDir + QStringLiteral("/nes/beta.konsolos"), QByteArray("konsolos"))) {
        FAIL_MSG("could not write the game files");
    }

    AppController controller(true);
    controller.library()->refresh();

    QQmlApplicationEngine engine;
    QQuickWindow *window = setupUi(engine, controller);
    CHECK(window != nullptr);
    CHECK(QTest::qWaitForWindowExposed(window));

    QObject *stack = nullptr;
    const auto currentItem = [&stack]() -> QObject * {
        return stack ? stack->property("currentItem").value<QObject *>() : nullptr;
    };
    const auto currentName = [&currentItem]() -> QString {
        QObject *item = currentItem();
        return item ? item->objectName() : QString();
    };

    // 1. Start: one page deep, on the systems screen.
    if (!QTest::qWaitFor([&] {
            stack = findObject(window, QStringLiteral("stack"));
            return stack && stack->property("depth").toInt() == 1;
        }, kTimeoutMs)) {
        FAIL_MSG("the stack is not ready");
    }
    if (!QTest::qWaitFor([&] { return currentName() == QStringLiteral("systemsScreen"); },
                         kTimeoutMs)) {
        FAIL_MSG("the systems screen did not open");
    }

    // 2. Move to the first system that reports games, then open it.
    int target = -1;
    const QVariantList systems = controller.library()->systems();
    for (int i = 0; i < int(systems.size()); ++i) {
        if (systems.at(i).toMap().value(QStringLiteral("gameCount")).toInt() > 0) {
            target = i;
            break;
        }
    }
    if (target < 0)
        FAIL_MSG("no system has games");
    for (int i = 0; i < target; ++i) {
        QTest::keyClick(window, Qt::Key_Right);
        QTest::qWait(80);
    }

    QTest::keyClick(window, Qt::Key_Return);
    if (!QTest::qWaitFor([&] { return currentName() == QStringLiteral("gamesScreen"); },
                         kTimeoutMs)) {
        FAIL_MSG("the game list did not open");
    }

    // 3. Down moves the highlight to the second game.
    QObject *gameList = nullptr;
    if (!QTest::qWaitFor([&] {
            gameList = findObject(window, QStringLiteral("gameList"));
            return gameList && gameList->property("count").toInt() == 2;
        }, kTimeoutMs)) {
        FAIL_MSG("the game list stayed empty");
    }

    QTest::keyClick(window, Qt::Key_Down);
    // The highlighted row is GamesScreen.currentIndex; the list view follows it.
    if (!QTest::qWaitFor([&] {
            QObject *screen = currentItem();
            return screen && screen->property("currentIndex").toInt() == 1;
        }, kTimeoutMs)) {
        FAIL_MSG("the down key was not handled");
    }

    // 4. Return starts "beta".
    QTest::keyClick(window, Qt::Key_Return);
    if (!QTest::qWaitFor([&] { return controller.session() != nullptr; }, kTimeoutMs))
        FAIL_MSG("the game did not start");
    CHECK(controller.currentGame().value(QStringLiteral("relPath")).toString()
              .endsWith(QStringLiteral("beta.konsolos")));

    // 5. Pause: no evdev scan codes from QTest, so call the session directly.
    QTest::qWait(300);
    CHECK(controller.session() != nullptr);
    controller.session()->pause();

    QObject *overlay = nullptr;
    if (!QTest::qWaitFor([&] {
            overlay = findObject(window, QStringLiteral("pauseOverlay"));
            return overlay && isShown(overlay);
        }, kTimeoutMs)) {
        FAIL_MSG("the pause menu did not open");
    }

    // 6. Up wraps to the last row, Return saves and quits.
    QTest::keyClick(window, Qt::Key_Up);
    if (!QTest::qWaitFor([&] { return overlay->property("currentRow").toInt() == 6; },
                         kTimeoutMs)) {
        FAIL_MSG("the menu did not reach its last row");
    }

    QTest::keyClick(window, Qt::Key_Return);
    if (!QTest::qWaitFor([&] { return controller.session() == nullptr; }, kTimeoutMs))
        FAIL_MSG("the session did not close");

    if (!QTest::qWaitFor([&] { return currentName() == QStringLiteral("gamesScreen"); },
                         kTimeoutMs)) {
        FAIL_MSG("did not return to the game list");
    }
    if (!QTest::qWaitFor([&] {
            for (QQuickItem *item = window->activeFocusItem(); item; item = item->parentItem()) {
                if (item->objectName() == QStringLiteral("gamesScreen"))
                    return true;
            }
            return false;
        }, kTimeoutMs)) {
        FAIL_MSG("the game list did not get focus");
    }

    // 7. Escape goes back; the library now reports an automatic save for beta.
    QTest::keyClick(window, Qt::Key_Escape);
    if (!QTest::qWaitFor([&] { return currentName() == QStringLiteral("systemsScreen"); },
                         kTimeoutMs)) {
        FAIL_MSG("did not return to the systems screen");
    }

    if (!QTest::qWaitFor([&] {
            const QVariantMap beta = findGame(controller.library(),
                                              QStringLiteral("nes/beta.konsolos"));
            return !beta.isEmpty() && beta.value(QStringLiteral("hasAutoState")).toBool();
        }, kTimeoutMs)) {
        FAIL_MSG("beta reported no automatic save");
    }

    if (!QTest::qWaitFor([&] { return isShown(findObject(window, QStringLiteral("continueCard"))); },
                         kTimeoutMs)) {
        FAIL_MSG("the continue card did not appear");
    }

    std::printf("ui_test: ok\n");
    return 0;
}
