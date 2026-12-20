// pt35-retro: PocketTerm35 için libretro ön yüzü.
// Kullanım: pt35-retro [<çekirdek.so> [oyun dosyası]]
// Argümansız çalışınca oyun kütüphanesi açılır. Kabuğun içinde Wayland
// istemcisi olarak, ya da tek başına "-platform eglfs" ile çalışır.
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>
#include <cstdio>

#include "app_controller.h"
#include "game_library.h"
#include "session.h"

// Pencereye gelen tuşları önce oturuma veren süzgeç
class KeyFilter : public QObject {
public:
    explicit KeyFilter(AppController *c)
        : m_c(c), m_shot(qEnvironmentVariableIsSet("PT35_SHOT")) {}

    bool eventFilter(QObject *o, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
            return m_c->handleKey(static_cast<QKeyEvent *>(e));
        case QEvent::FocusOut:
        case QEvent::WindowDeactivate:
            // Ekran görüntüsü alırken sahte odak kaybı oyunu duraklatmasın.
            if (!m_shot)
                m_c->focusLost();
            break;
        default:
            break;
        }
        return QObject::eventFilter(o, e);
    }

private:
    AppController *m_c;
    bool m_shot;
};

namespace {

// İlk oyunu olan sistemin kimliği; games verilirse oyunları da döner.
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
    // Çekirdeğin GL dokusu yalnızca OpenGL arka ucunda kullanılabilir.
    qputenv("QSG_RHI_BACKEND", "opengl");
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QGuiApplication app(argc, argv);
    app.setApplicationName("pt35-retro");

    const QStringList args = app.arguments();
    if (args.size() > 3) {
        std::fprintf(stderr, "kullanım: pt35-retro [<çekirdek.so> [oyun]]\n");
        return 2;
    }
    const bool libraryMode = args.size() < 2;

    AppController controller(libraryMode);
    if (libraryMode) {
        controller.library()->refresh();
    } else {
        QString error;
        if (!controller.startDirect(args.at(1), args.value(2), &error)) {
            std::fprintf(stderr, "pt35-retro: %s\n", qPrintable(error));
            return 1;
        }
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("app", &controller);
    // Qt 6.4 ile uyumlu olsun diye loadFromModule (6.5+) yerine kaynak yolu
    engine.load(QUrl(QStringLiteral("qrc:/Pt35Retro/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    KeyFilter filter(&controller);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (window)
        window->installEventFilter(&filter);

    // Geliştirme: PT35_SHOT=dosya.png 1,5 sn sonra görüntüyü kaydedip çıkar.
    // PT35_SHOT_MENU=1 oyun içi menüyü açar (yalnızca doğrudan mod).
    // PT35_SHOT_SCREEN=games oyun listesini, PT35_SHOT_PLAY=<sıra> oyunu açar
    // (yalnızca kütüphane modu).
    if (window && qEnvironmentVariableIsSet("PT35_SHOT")) {
        if (libraryMode) {
            if (qEnvironmentVariableIsSet("PT35_SHOT_PLAY")) {
                const int index = qEnvironmentVariableIntValue("PT35_SHOT_PLAY");
                QTimer::singleShot(300, &controller, [&controller, index] {
                    QVariantList games;
                    if (firstSystemWithGames(controller.library(), &games).isEmpty())
                        return;
                    const int at = qBound(0, index, int(games.size()) - 1);
                    controller.play(games.at(at).toMap(), false);
                });
            } else if (qEnvironmentVariable("PT35_SHOT_SCREEN") == QLatin1String("games")) {
                QTimer::singleShot(300, &controller, [&controller] {
                    const QString id = firstSystemWithGames(controller.library(), nullptr);
                    if (!id.isEmpty())
                        controller.debugOpenGames(id);   // QML listeyi açar
                });
            }
        } else if (qEnvironmentVariableIntValue("PT35_SHOT_MENU") == 1) {
            QTimer::singleShot(1000, &controller, [&controller] {
                if (Session *s = controller.session())
                    s->pause();
            });
        }
        QTimer::singleShot(1500, window, [window] {
            window->grabWindow().save(qEnvironmentVariable("PT35_SHOT"));
            QCoreApplication::quit();
        });
    }
    return app.exec();
}
