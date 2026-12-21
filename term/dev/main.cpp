#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QScreen>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlextensionplugin.h>

#include "translations.h"

#ifdef KONSOLOS_TERM_STATIC_PLUGINS
Q_IMPORT_QML_PLUGIN(Konsolos_TerminalPlugin)
Q_IMPORT_QML_PLUGIN(Konsolos_CommonPlugin)
#endif

namespace {

void loadFonts()
{
    const QByteArray path = qgetenv("KONSOLOS_TERM_FONT_DIR");
    if (path.isEmpty())
        return;
    const QDir dir(QString::fromLocal8Bit(path));
    const QStringList files = dir.entryList({QStringLiteral("*.ttf"), QStringLiteral("*.otf")}, QDir::Files);
    for (const QString &file : files)
        QFontDatabase::addApplicationFont(dir.filePath(file));
}

QImage grab(QWindow *window)
{
    if (auto *quick = qobject_cast<QQuickWindow *>(window))
        return quick->grabWindow();
    if (window && window->screen())
        return window->screen()->grabWindow(window->winId()).toImage();
    return QImage();
}

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setDesktopFileName(QStringLiteral("konsolos-term-dev"));
    installTranslations(&app);
    loadFonts();

    QStringList args = QCoreApplication::arguments().mid(1);
    const bool statusBar = args.removeAll(QStringLiteral("--status")) > 0;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("devArgs"), args);
    engine.rootContext()->setContextProperty(QStringLiteral("devStatusBar"), statusBar);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Konsolos/TerminalDev/dev/DevMain.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    const QString shotPath = qEnvironmentVariable("KONSOLOS_SHOT");
    if (!shotPath.isEmpty()) {
        bool ok = false;
        int delay = qEnvironmentVariableIntValue("KONSOLOS_SHOT_DELAY", &ok);
        if (!ok || delay <= 0)
            delay = 1500;
        const bool withMenu = qEnvironmentVariableIntValue("KONSOLOS_SHOT_MENU") == 1;

        QWindow *window = qobject_cast<QWindow *>(engine.rootObjects().constFirst());
        if (window) {
            if (withMenu) {
                QQmlApplicationEngine *enginePtr = &engine;
                QTimer::singleShot(qMax(0, delay - 300), &app, [enginePtr]() {
                    if (enginePtr->rootObjects().isEmpty())
                        return;
                    QObject *top = enginePtr->rootObjects().constFirst();
                    QObject *terminal = top->findChild<QObject *>(QStringLiteral("terminalApp"));
                    if (terminal)
                        QMetaObject::invokeMethod(terminal, "openMenu");
                });
            }
            QTimer::singleShot(delay, &app, [window, shotPath]() {
                const QImage image = grab(window);
                if (!image.isNull())
                    image.save(shotPath);
                QCoreApplication::quit();
            });
        }
    }

    return app.exec();
}
