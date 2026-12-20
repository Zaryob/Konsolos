#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QtQml/qqmlextensionplugin.h>

#include "translations.h"

Q_IMPORT_QML_PLUGIN(PT35Plugin)

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("pt35-greeter"));
    installTranslations(&app);

    QQmlApplicationEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    engine.loadFromModule("PT35.Greeter", "Main");
#else
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/PT35/Greeter/qml/Main.qml")));
#endif
    return app.exec();
}
