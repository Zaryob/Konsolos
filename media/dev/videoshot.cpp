// Development tool, not installed: plays a file in VideoView and saves a
// screenshot after a delay. Run with eglfs (headless) to check the real GPU path:
//   videoshot <file> <out.png> [delay-ms] [seek-seconds]
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>
#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(Konsolos_MediaPlugin)
Q_IMPORT_QML_PLUGIN(Konsolos_CommonPlugin)

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() < 3)
        return 2;
    QQmlApplicationEngine engine;
    engine.loadData(QByteArrayLiteral(R"(
import QtQuick
import Konsolos.Media
Window {
    width: 640; height: 480; visible: true; color: "black"
    property alias video: v
    VideoView { id: v; anchors.fill: parent }
}
)"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QObject *video = win->property("video").value<QObject *>();
    video->setProperty("source", args.at(1));
    const int delay = args.size() > 3 ? args.at(3).toInt() : 4000;
    if (args.size() > 4)
        QTimer::singleShot(1500, video, [video, s = args.at(4).toDouble()] {
            QMetaObject::invokeMethod(video, "seekRelative", Q_ARG(double, s));
        });
    QTimer::singleShot(delay, &app, [win, out = args.at(2), video] {
        win->grabWindow().save(out);
        qInfo("codec=%s hardware=%d size=%s pos=%.1f", qPrintable(video->property("codec").toString()),
              video->property("hardware").toBool(), qPrintable(video->property("resolution").toString()),
              video->property("position").toDouble());
        QCoreApplication::quit();
    });
    return app.exec();
}
