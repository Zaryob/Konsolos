// konsolos-retro: the libretro front end for the PocketTerm35.
// Usage: konsolos-retro [<core.so> [game]]
// Without arguments it opens the game library. Runs inside the shell as a Wayland
// client, or on its own with "-platform eglfs".
#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <QTimer>
#include <csignal>
#include <cstdio>
#include <sys/socket.h>
#include <unistd.h>

#include "app_controller.h"
#include "game_library.h"
#include "gamestatebus.h"
#include "session.h"
#include "translations.h"
#include "ui_setup.h"

namespace {

int signalFds[2] = {-1, -1};

void signalHandler(int)
{
    const char byte = 1;
    if (signalFds[0] >= 0)
        (void)::write(signalFds[0], &byte, 1);
}

// SIGTERM/SIGINT/SIGHUP: a socket pair that writes to itself + QSocketNotifier.
void installSignalHandlers(QObject *parent)
{
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, signalFds) != 0)
        return;

    auto *notifier = new QSocketNotifier(signalFds[1], QSocketNotifier::Read, parent);
    QObject::connect(notifier, &QSocketNotifier::activated, notifier, [notifier] {
        char byte = 0;
        (void)::read(signalFds[1], &byte, 1);
        notifier->setEnabled(false);
        // exec() returns; the AppController on main's stack tears down the session and the SRAM is written.
        QCoreApplication::quit();
    });

    struct sigaction action {};
    action.sa_handler = &signalHandler;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    ::sigaction(SIGTERM, &action, nullptr);
    ::sigaction(SIGINT, &action, nullptr);
    ::sigaction(SIGHUP, &action, nullptr);
}

// First system that has games; also returns its games when asked.
QString firstSystemWithGames(GameLibrary *library, QVariantList *games)
{
    const QVariantList systems = library->systems();
    for (const QVariant &entry : systems) {
        const QString id = entry.toMap().value("id").toString();
        const QVariantList list = library->games(id, QStringLiteral("all"));
        if (list.isEmpty())
            continue;
        if (games)
            *games = list;
        return id;
    }
    return {};
}

} // namespace

int main(int argc, char *argv[])
{
    // The core's GL texture is only available with the OpenGL backend.
    setupGraphics();
    QGuiApplication app(argc, argv);
    app.setApplicationName("konsolos-retro");
    installTranslations(&app);
    installSignalHandlers(&app);

    const QStringList args = app.arguments();
    if (args.size() > 3) {
        std::fprintf(stderr, "usage: konsolos-retro [<core.so> [game]]\n");
        return 2;
    }
    const bool libraryMode = args.size() < 2;

    AppController controller(libraryMode);
    if (libraryMode)
        controller.library()->refresh();

    // A running session means a game is on screen (paused counts too).
    GameStateBus gameState;
    QObject::connect(&controller, &AppController::sessionChanged, &gameState,
                     [&controller, &gameState] { gameState.setPlaying(controller.session() != nullptr); });
    gameState.setPlaying(controller.session() != nullptr);

    QQmlApplicationEngine engine;
    QQuickWindow *window = setupUi(engine, controller);
    if (!window)
        return 1;

    controller.startGamepads();

    // Direct mode: the core is loaded only once the scene graph is ready
    // (the shared OpenGL context has to exist).
    if (!libraryMode) {
        auto start = [&controller, core = args.at(1), rom = args.value(2)] {
            QString error;
            if (!controller.startDirect(core, rom, &error)) {
                std::fprintf(stderr, "konsolos-retro: %s\n", qPrintable(error));
                QCoreApplication::exit(1);
            }
        };
        if (window->isSceneGraphInitialized())
            QTimer::singleShot(0, &app, start);
        else
            QObject::connect(window, &QQuickWindow::sceneGraphInitialized, &app, start,
                             Qt::QueuedConnection);
    }
    // Development: KONSOLOS_SHOT=file.png saves the screen after 1.5 s and exits.
    // KONSOLOS_SHOT_MENU=1 opens the in-game menu (direct mode only).
    // KONSOLOS_SHOT_SCREEN=games opens the game list, =emulators the emulator list and KONSOLOS_SHOT_PLAY=<index> a game
    // (library mode only).
    if (qEnvironmentVariableIsSet("KONSOLOS_SHOT")) {
        if (libraryMode) {
            if (qEnvironmentVariableIsSet("KONSOLOS_SHOT_PLAY")) {
                const int index = qEnvironmentVariableIntValue("KONSOLOS_SHOT_PLAY");
                QTimer::singleShot(300, &controller, [&controller, index] {
                    QVariantList games;
                    if (firstSystemWithGames(controller.library(), &games).isEmpty())
                        return;
                    const int at = qBound(0, index, int(games.size()) - 1);
                    controller.play(games.at(at).toMap(), false);
                });
            } else if (qEnvironmentVariable("KONSOLOS_SHOT_SCREEN") == QLatin1String("games")) {
                QTimer::singleShot(300, &controller, [&controller] {
                    const QString id = firstSystemWithGames(controller.library(), nullptr);
                    if (!id.isEmpty())
                        controller.debugOpenGames(id);   // QML opens the list
                });
            } else if (qEnvironmentVariable("KONSOLOS_SHOT_SCREEN") == QLatin1String("emulators")) {
                QTimer::singleShot(300, &controller, &AppController::debugOpenEmulators);
            }
        } else if (qEnvironmentVariableIntValue("KONSOLOS_SHOT_MENU") == 1) {
            QTimer::singleShot(1000, &controller, [&controller] {
                if (Session *s = controller.session())
                    s->pause();
            });
        }
        // KONSOLOS_SHOT_DELAY (ms): takes the picture later, for games that start slowly.
        const int delay = qEnvironmentVariableIsSet("KONSOLOS_SHOT_DELAY")
                              ? qBound(200, qEnvironmentVariableIntValue("KONSOLOS_SHOT_DELAY"), 120000)
                              : 1500;
        QTimer::singleShot(delay, window, [window] {
            window->grabWindow().save(qEnvironmentVariable("KONSOLOS_SHOT"));
            QCoreApplication::quit();
        });
    }
    return app.exec();
}
