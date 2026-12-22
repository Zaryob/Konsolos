// konsolos-app-runner: runs one community app in its own process and QML
// engine, behind the permission gates of the manifest. In the shell it is
// an ordinary Wayland window; on a desktop it opens a 640×480 preview.
//
//   konsolos-app-runner [--check] [--window] <app folder>
//
// SIGHUP reloads the QML (used by `kons gonder --izle`).
#include "gates.h"
#include "kapp.h"
#include "manifest.h"
#include "package.h"
#include "translations.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLibraryInfo>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <QUrl>
#include <QtQml/qqmlextensionplugin.h>

#include <csignal>
#include <cstdio>
#include <sys/socket.h>
#include <unistd.h>

Q_IMPORT_QML_PLUGIN(Konsolos_UIPlugin)
Q_IMPORT_QML_PLUGIN(Konsolos_CommonPlugin)

namespace {

int g_reloadPipe[2] = {-1, -1};

void onHangup(int)
{
    const char c = 1;
    (void)!::write(g_reloadPipe[1], &c, 1);
}

// Everything the app says also goes to its log, where Katip finds out what went wrong.
QFile *g_log = nullptr;
constexpr qint64 kMaxLogBytes = 256 * 1024;

void logMessage(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const QByteArray line = qFormatLogMessage(type, context, message).toUtf8() + '\n';
    std::fputs(line.constData(), stderr);
    if (g_log && g_log->size() + line.size() <= kMaxLogBytes) {
        g_log->write(line);
        g_log->flush();
    }
}

// The wrapper only hosts the app's own root item; it is served from qrc so
// the import gate lets it through.
const char kWrapper[] = R"(
import QtQuick
Window {
    id: win
    width: 640; height: 480
    color: "#0D1013"
    property url entry
    property int generation: 0
    Loader {
        id: app
        anchors.fill: parent
        focus: true
        source: win.generation >= 0 ? win.entry : ""
        onStatusChanged: if (status === Loader.Error) errorText.visible = true
        onLoaded: item.forceActiveFocus()
    }
    Text {
        id: errorText
        visible: false
        anchors.centerIn: parent
        width: parent.width - 60
        wrapMode: Text.Wrap
        color: "#FF7B72"
        font.family: "JetBrains Mono"
        text: "The app could not be loaded. Run it with kons onizle to see why."
    }
    function reload() {
        errorText.visible = false
        app.source = ""
        win.generation++
        app.source = win.entry
    }
}
)";

} // namespace

int main(int argc, char **argv)
{
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    const bool checkOnly = args.removeAll(QStringLiteral("--check")) > 0;
    const bool windowed = args.removeAll(QStringLiteral("--window")) > 0;
    if (args.size() != 1) {
        std::fprintf(stderr, "usage: konsolos-app-runner [--check] [--window] <app folder>\n");
        return 2;
    }
    const QString dir = QDir(args.first()).absolutePath();

    apps::Manifest m;
    QString error;
    if (!apps::checkAppDir(dir, &m, &error)) {
        std::fprintf(stderr, "konsolos-app-runner: %s\n", qPrintable(error));
        return 2;
    }
    // --check needs no display, so it runs before the GUI application exists.
    if (checkOnly) {
        std::printf("%s %s: ok\n", qPrintable(m.id), qPrintable(m.version));
        return 0;
    }

    QGuiApplication app(argc, argv);

    QFile log(apps::logPath(m.id));
    if (QDir().mkpath(QFileInfo(log).absolutePath()) && log.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        g_log = &log;
        qInstallMessageHandler(logMessage);
    }

    // Texts of Konsolos.UI itself (the "Close" hint, dialog buttons).
    installTranslations(&app);
    QGuiApplication::setApplicationName(m.id);
    QGuiApplication::setApplicationDisplayName(m.name);
    // The shell matches windows by this (xdg app_id).
    QGuiApplication::setDesktopFileName(m.id);

    KApp::Config config;
    config.id = m.id;
    config.name = m.name;
    config.accent = m.accent;
    const QByteArray base = qgetenv("KONSOLOS_APPS_DIR");
    config.dataDir = (base.isEmpty() ? QDir::homePath() + QStringLiteral("/.local/share/konsolos")
                                     : QString::fromLocal8Bit(base))
                     + QStringLiteral("/app-data/") + m.id;
    if (m.permissions.files == QLatin1String("documents"))
        config.documentsDir = QDir::homePath() + QStringLiteral("/Documents");
    config.notifications = m.permissions.notifications;
    KApp::configure(config);

    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(new apps::NetworkGate(m.permissions.network));
    apps::ImportGate gate(dir, QLibraryInfo::path(QLibraryInfo::QmlImportsPath));
    engine.addUrlInterceptor(&gate);
    // The app folder itself is not an import path: modules come from Qt and qrc.
    engine.setImportPathList({QStringLiteral("qrc:/qt/qml"), QLibraryInfo::path(QLibraryInfo::QmlImportsPath)});

    engine.loadData(QByteArray(kWrapper), QUrl(QStringLiteral("qrc:/konsolos-runner/Wrapper.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    win->setTitle(m.name);
    win->setProperty("entry", QUrl::fromLocalFile(dir + QLatin1Char('/') + m.entry));
    if (windowed || qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
        win->show();
    else
        win->showFullScreen();

    // SIGHUP → reload through a self-pipe (no Qt calls in the handler).
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, g_reloadPipe) == 0) {
        auto *n = new QSocketNotifier(g_reloadPipe[0], QSocketNotifier::Read, &app);
        QObject::connect(n, &QSocketNotifier::activated, &app, [&engine, win] {
            char c;
            (void)!::read(g_reloadPipe[0], &c, 1);
            engine.clearComponentCache();
            QMetaObject::invokeMethod(win, "reload");
            std::fprintf(stderr, "konsolos-app-runner: reloaded\n");
        });
        std::signal(SIGHUP, onHangup);
    }
    const int code = app.exec();
    qInstallMessageHandler(nullptr);
    return code;
}
