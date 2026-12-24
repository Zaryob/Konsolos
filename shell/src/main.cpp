#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSettings>
#include <QTimer>
#include <QVariant>
#include <QtQml/qqmlextensionplugin.h>

#include <pwd.h>
#include <unistd.h>

#include "apphost.h"
#include "crashnote.h"
#include "displaypower.h"
#include "inputrouter.h"
#include "logindwatcher.h"
#include "notifierbus.h"
#include "translations.h"

Q_IMPORT_QML_PLUGIN(Konsolos_CommonPlugin)
Q_IMPORT_QML_PLUGIN(Konsolos_AssistantPlugin)
#ifdef KONSOLOS_HAVE_SYSMON
Q_IMPORT_QML_PLUGIN(Konsolos_SystemPlugin)
#endif
#ifdef KONSOLOS_HAVE_SSH
Q_IMPORT_QML_PLUGIN(Konsolos_SshPlugin)
#endif
#ifdef KONSOLOS_HAVE_NETWORK
Q_IMPORT_QML_PLUGIN(Konsolos_NetworkPlugin)
#endif
#ifdef KONSOLOS_HAVE_FILES
Q_IMPORT_QML_PLUGIN(Konsolos_FilesPlugin)
#endif
#ifdef KONSOLOS_HAVE_TERM
Q_IMPORT_QML_PLUGIN(Konsolos_TerminalPlugin)
#endif
#ifdef KONSOLOS_HAVE_MEDIA
Q_IMPORT_QML_PLUGIN(Konsolos_MediaPlugin)
#endif
#ifdef KONSOLOS_HAVE_PINS
Q_IMPORT_QML_PLUGIN(Konsolos_PinsPlugin)
#endif
#ifdef KONSOLOS_HAVE_STORE
Q_IMPORT_QML_PLUGIN(Konsolos_StorePlugin)
#endif
#ifdef KONSOLOS_HAVE_APPS
Q_IMPORT_QML_PLUGIN(Konsolos_AppsPlugin)
#endif

namespace {

QString currentUserName()
{
    const struct passwd *pw = ::getpwuid(::getuid());
    if (!pw || !pw->pw_name)
        return QString();
    return QString::fromLocal8Bit(pw->pw_name);
}

// ~/.config/konsolos/konsolos.conf [display] off_after_minutes (0 = never).
// [ekran] kapanma_dk is its earlier name.
double readIdleMinutes()
{
    const QString path = QDir::homePath()
        + QStringLiteral("/.config/konsolos/konsolos.conf");
    QSettings cfg(path, QSettings::IniFormat);
    return cfg.value(QStringLiteral("display/off_after_minutes"),
                     cfg.value(QStringLiteral("ekran/kapanma_dk"), 0)).toDouble();
}

} // namespace

// konsolos-shell: a Wayland compositor written with Qt Quick.
// On the device it runs directly on EGLFS (KMS/DRM); for tests on a desktop it opens
// as a window on the xcb or wayland platform.
//
// Options:
//   --window             a window instead of full screen
//   --screenshot <file>  save a picture of the window after 2.5 s (test)
int main(int argc, char *argv[])
{
    installCrashNote();

    // Tiled buffers of the Pi 5's V3D: the wayland-egl integration shows them garbled,
    // while linux-dmabuf (format + modifier) passes them on correctly. Tried on the device.
    if (!qEnvironmentVariableIsSet("QT_WAYLAND_HARDWARE_INTEGRATION"))
        qputenv("QT_WAYLAND_HARDWARE_INTEGRATION", "linux-dmabuf-unstable-v1");

    // So that the compositor can share textures with clients.
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    // Qt asks the desktop portal something as soon as it starts. Our display is not there yet, so
    // the portal would fail, and every program after it would wait two minutes for an answer.
    const bool portalChosen = qEnvironmentVariableIsSet("QT_NO_XDG_DESKTOP_PORTAL");
    if (!portalChosen)
        qputenv("QT_NO_XDG_DESKTOP_PORTAL", "1");
    QGuiApplication app(argc, argv);
    // The programs started from here do use it.
    if (!portalChosen)
        qunsetenv("QT_NO_XDG_DESKTOP_PORTAL");
    app.setApplicationName(QStringLiteral("konsolos-shell"));
    installTranslations(&app);

    if (qEnvironmentVariableIsEmpty("XDG_RUNTIME_DIR")) {
        const QString dir = QDir::tempPath() + QStringLiteral("/konsolos-runtime-") + qEnvironmentVariable("USER");
        QDir().mkpath(dir);
        QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("XDG_RUNTIME_DIR", dir.toUtf8());
    }

    // The input router installs an application-wide event filter; it is destroyed after the
    // engine and the QML. The list of apps lives here too.
    InputRouter router;
    AppHost appHost;

    // loginctl lock-session / unlock-session -> lock screen.
    LogindWatcher logind;

    // The DRM master fd belongs to Qt; turn the screen on before it goes away.
    DisplayPower displayPower;

    NotifierBus notifierBus;
    QQmlApplicationEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));

    // The keyboard layout sent to clients must match the shell's: pass the XKB_DEFAULT_*
    // values on to QML. Empty ones keep Qt's own default.
    QVariantMap xkb;
    xkb.insert(QStringLiteral("layout"), qEnvironmentVariable("XKB_DEFAULT_LAYOUT"));
    xkb.insert(QStringLiteral("variant"), qEnvironmentVariable("XKB_DEFAULT_VARIANT"));
    xkb.insert(QStringLiteral("options"), qEnvironmentVariable("XKB_DEFAULT_OPTIONS"));
    xkb.insert(QStringLiteral("model"), qEnvironmentVariable("XKB_DEFAULT_MODEL"));
    engine.rootContext()->setContextProperty(QStringLiteral("konsolosXkb"), xkb);
    engine.rootContext()->setContextProperty(QStringLiteral("inputRouter"), &router);
    engine.rootContext()->setContextProperty(QStringLiteral("appHost"), &appHost);
    engine.rootContext()->setContextProperty(QStringLiteral("logind"), &logind);
    engine.rootContext()->setContextProperty(QStringLiteral("displayPower"), &displayPower);
    engine.rootContext()->setContextProperty(QStringLiteral("konsolosIdleMinutes"), readIdleMinutes());
    engine.rootContext()->setContextProperty(QStringLiteral("konsolosUser"), currentUserName());

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Konsolos.Shell", "Main");

    // Start listening once the Connections objects in QML exist.
    logind.start();

    const QStringList args = app.arguments();
    const int shotIdx = args.indexOf(QStringLiteral("--screenshot"));
    if (shotIdx >= 0 && shotIdx + 1 < args.size()) {
        const QString file = args.at(shotIdx + 1);
        QTimer::singleShot(2500, &app, [&engine, file] {
            for (QObject *obj : engine.rootObjects()) {
                // The root object is the WaylandCompositor; its window is called "shellWindow" in QML.
                auto *win = obj->findChild<QQuickWindow *>(QStringLiteral("shellWindow"));
                if (!win)
                    win = qobject_cast<QQuickWindow *>(obj);
                if (win) {
                    win->grabWindow().save(file);
                    return;
                }
            }
            qWarning("konsolos-shell: no window found for the screenshot");
        });
    }
    const int code = app.exec();
    qInfo("konsolos-shell: ended, exit code %d", code);
    return code;
}
