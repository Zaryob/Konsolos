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

// konsolos-shell: Qt Quick ile yazılmış Wayland kompozitörü.
// Cihazda EGLFS (KMS/DRM) üzerinde doğrudan çalışır, masaüstünde test için
// xcb ya da wayland platformunda pencere olarak açılır.
//
// Seçenekler:
//   --window              tam ekran yerine pencere
//   --screenshot <dosya>  2,5 sn sonra pencerenin görüntüsünü kaydet (test)
int main(int argc, char *argv[])
{
    // Pi 5 V3D döşemeli arabellekler: wayland-egl bütünleşmesi onları bozuk
    // gösteriyor; linux-dmabuf (biçim + düzenleyici) doğru aktarıyor. Cihazda denendi.
    if (!qEnvironmentVariableIsSet("QT_WAYLAND_HARDWARE_INTEGRATION"))
        qputenv("QT_WAYLAND_HARDWARE_INTEGRATION", "linux-dmabuf-unstable-v1");

    // Kompozitör istemcilerle doku paylaşabilsin diye.
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("konsolos-shell"));
    installTranslations(&app);

    if (qEnvironmentVariableIsEmpty("XDG_RUNTIME_DIR")) {
        const QString dir = QDir::tempPath() + QStringLiteral("/konsolos-runtime-") + qEnvironmentVariable("USER");
        QDir().mkpath(dir);
        QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("XDG_RUNTIME_DIR", dir.toUtf8());
    }

    // Giriş yönlendirici uygulama geneli olay süzgecini kurar; motor ve QML
    // yıkıldıktan sonra yok edilir. Uygulama listesi de burada yaşar.
    InputRouter router;
    AppHost appHost;

    // loginctl lock-session / unlock-session -> kilit ekranı.
    LogindWatcher logind;

    // DRM master fd'si Qt'ye ait; yok edilmeden önce ekranı aç.
    DisplayPower displayPower;

    NotifierBus notifierBus;
    QQmlApplicationEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));

    // İstemcilere gönderilen klavye düzeni kabuğunkiyle aynı olsun: XKB_DEFAULT_*
    // değerlerini QML'e aktar. Boş olanlar Qt'nin kendi varsayılanını korur.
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

    // QML'deki Connections nesneleri kurulduktan sonra dinlemeye başla.
    logind.start();

    const QStringList args = app.arguments();
    const int shotIdx = args.indexOf(QStringLiteral("--screenshot"));
    if (shotIdx >= 0 && shotIdx + 1 < args.size()) {
        const QString file = args.at(shotIdx + 1);
        QTimer::singleShot(2500, &app, [&engine, file] {
            for (QObject *obj : engine.rootObjects()) {
                // Kök nesne WaylandCompositor; penceresi QML'de "shellWindow" adını taşır.
                auto *win = obj->findChild<QQuickWindow *>(QStringLiteral("shellWindow"));
                if (!win)
                    win = qobject_cast<QQuickWindow *>(obj);
                if (win) {
                    win->grabWindow().save(file);
                    return;
                }
            }
            qWarning("konsolos-shell: ekran görüntüsü için pencere bulunamadı");
        });
    }
    return app.exec();
}
