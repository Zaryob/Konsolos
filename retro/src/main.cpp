// konsolos-retro: libretro front end for the PocketTerm35.
// Usage: konsolos-retro [<core.so> [game]]
// Without arguments the game library opens. Runs as a Wayland client inside the
// shell, or stand-alone with "-platform eglfs".
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>
#include <cstdio>

#include "app_controller.h"
#include "game_library.h"
#include "session.h"
#include "translations.h"
#include "ui_setup.h"

namespace {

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
    qputenv("QSG_RHI_BACKEND", "opengl");
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QGuiApplication app(argc, argv);
    app.setApplicationName("konsolos-retro");
    installTranslations(&app);

    const QStringList args = app.arguments();
    if (args.size() > 3) {
        std::fprintf(stderr, "kullanım: konsolos-retro [<çekirdek.so> [oyun]]\n");
        return 2;
    }
    const bool libraryMode = args.size() < 2;

    AppController controller(libraryMode);
    if (libraryMode) {
        controller.library()->refresh();
    } else {
        QString error;
        if (!controller.startDirect(args.at(1), args.value(2), &error)) {
            std::fprintf(stderr, "konsolos-retro: %s\n", qPrintable(error));
            return 1;
        }
    }

    QQmlApplicationEngine engine;
    QQuickWindow *window = setupUi(engine, controller);
    if (!window)
        return 1;

    // Development: KONSOLOS_SHOT=file.png grabs the screen after 1.5 s and quits.
    // KONSOLOS_SHOT_MENU=1 opens the in-game menu (direct mode only).
    // KONSOLOS_SHOT_SCREEN=games opens the game list, KONSOLOS_SHOT_PLAY=<index> a game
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
            }
        } else if (qEnvironmentVariableIntValue("KONSOLOS_SHOT_MENU") == 1) {
            QTimer::singleShot(1000, &controller, [&controller] {
                if (Session *s = controller.session())
                    s->pause();
            });
        }
        QTimer::singleShot(1500, window, [window] {
            window->grabWindow().save(qEnvironmentVariable("KONSOLOS_SHOT"));
            QCoreApplication::quit();
        });
    }
    return app.exec();
}
