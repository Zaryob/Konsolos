// pt35-retro: PocketTerm35 için libretro ön yüzü.
// Kullanım: pt35-retro <çekirdek.so> [oyun dosyası]
// Kabuğun içinde Wayland istemcisi olarak, ya da tek başına
// "-platform eglfs" ile çalışır.
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>
#include <cstdio>

#include "audio_output.h"
#include "session.h"

// Pencereye gelen tuşları önce oturuma veren süzgeç
class KeyFilter : public QObject {
public:
    explicit KeyFilter(Session *s)
        : m_s(s), m_shot(qEnvironmentVariableIsSet("PT35_SHOT")) {}

    bool eventFilter(QObject *o, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
            return m_s->handleKey(static_cast<QKeyEvent *>(e));
        case QEvent::FocusOut:
        case QEvent::WindowDeactivate:
            // Ekran görüntüsü alırken sahte odak kaybı oyunu duraklatmasın.
            if (!m_shot)
                m_s->focusLost();
            break;
        default:
            break;
        }
        return QObject::eventFilter(o, e);
    }

private:
    Session *m_s;
    bool m_shot;
};

int main(int argc, char *argv[])
{
    // Çekirdeğin GL dokusu yalnızca OpenGL arka ucunda kullanılabilir.
    qputenv("QSG_RHI_BACKEND", "opengl");
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QGuiApplication app(argc, argv);
    app.setApplicationName("pt35-retro");

    const QStringList args = app.arguments();
    if (args.size() < 2) {
        std::fprintf(stderr, "kullanım: pt35-retro <çekirdek.so> [oyun]\n");
        return 2;
    }

    Session session;
    QString error;
    if (!session.start(args.at(1), args.value(2), &error)) {
        std::fprintf(stderr, "pt35-retro: %s\n", qPrintable(error));
        return 1;
    }

    // Oturumdan sonra oluşturulur; önce durdurulur (yıkım sırası).
    AudioOutput audio(session.audio());
    audio.start();
    std::fprintf(stderr, "pt35-retro: ses çıkışı %s\n", qPrintable(audio.backendName()));

    const QString inputMap = QStandardPaths::locate(QStandardPaths::GenericConfigLocation,
                                                    "pt35/retro/input.json");
    if (!session.loadInputMap(inputMap.isEmpty() ? ":/Pt35Retro/config/input.json" : inputMap))
        std::fprintf(stderr, "pt35-retro: tuş eşlemesi okunamadı\n");

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("retroSession", &session);
    QObject::connect(&session, &Session::quitRequested, &app, &QCoreApplication::quit);
    // Qt 6.4 ile uyumlu olsun diye loadFromModule (6.5+) yerine kaynak yolu
    engine.load(QUrl(QStringLiteral("qrc:/Pt35Retro/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    KeyFilter filter(&session);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (window)
        window->installEventFilter(&filter);

    // Geliştirme: PT35_SHOT=dosya.png ise 1,5 sn sonra pencerenin görüntüsünü
    // kaydedip çıkar; PT35_SHOT_MENU=1 ise önce oyun içi menüyü açar.
    if (window && qEnvironmentVariableIsSet("PT35_SHOT")) {
        if (qEnvironmentVariableIntValue("PT35_SHOT_MENU"))
            QTimer::singleShot(1000, &session, &Session::pause);
        QTimer::singleShot(1500, window, [window] {
            window->grabWindow().save(qEnvironmentVariable("PT35_SHOT"));
            QCoreApplication::quit();
        });
    }
    return app.exec();
}
