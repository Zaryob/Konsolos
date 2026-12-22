// App framework tests: manifest rules, package checks (paths, links, size),
// install/remove through the registry, the network and import gates, and
// the KApp file sandbox.
#include "appregistry.h"
#include "gates.h"
#include "kapp.h"
#include "manifest.h"
#include "package.h"

#include <QDir>
#include <QFile>
#include <QLibraryInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

namespace {

// Built line by line: moc's preprocessor would read "#" lines in a raw string.
const QByteArray kGood =
    "\n"
    "# comment\n"
    "[app]\n"
    "id = \"io.example.hello\"   # trailing comment\n"
    "name = \"Hello \\\"World\\\"\"\n"
    "version = \"1.2.0\"\n"
    "entry = \"qml/Main.qml\"\n"
    "accent = \"#E3B341\"\n"
    "\n"
    "[permissions]\n"
    "network = [\"api.example.dev\", \"tiles.example.org\"]\n"
    "notifications = true\n"
    "files = \"documents\"\n";

QString makeZip(const QString &srcDir, const QString &zip, const QStringList &extra = {})
{
    QProcess p;
    p.setWorkingDirectory(srcDir);
    p.start(QStringLiteral("zip"), QStringList{QStringLiteral("-qry"), zip, QStringLiteral(".")} + extra);
    p.waitForFinished(15000);
    return p.exitCode() == 0 ? zip : QString();
}

} // namespace

class AppsTest : public QObject
{
    Q_OBJECT

private slots:
    void manifestGood()
    {
        apps::Manifest m;
        QString err;
        QVERIFY2(apps::parseManifest(kGood, &m, &err), qPrintable(err));
        QCOMPARE(m.id, QStringLiteral("io.example.hello"));
        QCOMPARE(m.name, QStringLiteral("Hello \"World\""));
        QCOMPARE(m.permissions.network.size(), 2);
        QVERIFY(m.permissions.notifications);
        QCOMPARE(m.permissions.files, QStringLiteral("documents"));
        QVERIFY(!m.permissions.gpio);
    }

    void manifestBad_data()
    {
        QTest::addColumn<QByteArray>("text");
        QTest::newRow("no app") << QByteArray("[permissions]\nnotifications = true\n");
        QTest::newRow("bad id") << QByteArray("[app]\nid = \"Hello\"\nname = \"x\"\nversion = \"1\"\n");
        QTest::newRow("unknown key") << QByteArray("[app]\nid = \"a.b\"\nname = \"x\"\nversion = \"1\"\nexec = \"sh\"\n");
        QTest::newRow("unknown section") << QByteArray("[app]\nid = \"a.b\"\nname = \"x\"\nversion = \"1\"\n[hooks]\n");
        QTest::newRow("entry escapes") << QByteArray("[app]\nid = \"a.b\"\nname = \"x\"\nversion = \"1\"\nentry = \"../x.qml\"\n");
        QTest::newRow("absolute entry") << QByteArray("[app]\nid = \"a.b\"\nname = \"x\"\nversion = \"1\"\nentry = \"/etc/x.qml\"\n");
        QTest::newRow("url as host") << QByteArray("[app]\nid = \"a.b\"\nname = \"x\"\nversion = \"1\"\n[permissions]\nnetwork = [\"https://x.dev\"]\n");
        QTest::newRow("wrong type") << QByteArray("[app]\nid = \"a.b\"\nname = \"x\"\nversion = \"1\"\n[permissions]\nnotifications = \"yes\"\n");
        QTest::newRow("bad files") << QByteArray("[app]\nid = \"a.b\"\nname = \"x\"\nversion = \"1\"\n[permissions]\nfiles = \"all\"\n");
        QTest::newRow("bad version") << QByteArray("[app]\nid = \"a.b\"\nname = \"x\"\nversion = \"one\"\n");
        QTest::newRow("unterminated") << QByteArray("[app]\nid = \"a.b\nname = \"x\"\nversion = \"1\"\n");
    }

    void manifestBad()
    {
        QFETCH(QByteArray, text);
        apps::Manifest m;
        QString err;
        QVERIFY(!apps::parseManifest(text, &m, &err));
        QVERIFY(!err.isEmpty());
    }

    void zipListingRules()
    {
        const QString listing = QStringLiteral(
            "Archive:  x.kpk\n"
            "-rw-r--r--  3.0 unx      120 tx       90 defN 26-Dec-22 02:35 manifest.toml\n"
            "drwxr-xr-x  3.0 unx        0 bx        0 stor 26-Dec-22 02:35 qml/\n"
            "-rw-r--r--  3.0 unx     2000 tx      700 defN 26-Dec-22 02:35 qml/Main dosya.qml\n");
        const auto entries = apps::parseZipInfo(listing);
        QCOMPARE(entries.size(), 3);
        QCOMPARE(entries.at(2).path, QStringLiteral("qml/Main dosya.qml"));
        QVERIFY(entries.at(1).isDir);
        QVERIFY(apps::checkEntries(entries).isEmpty());

        auto bad = entries;
        bad.append({QStringLiteral("../evil"), 1, false, false});
        QVERIFY(apps::checkEntries(bad).contains(QStringLiteral("unsafe")));
        bad = entries;
        bad.append({QStringLiteral("/etc/passwd"), 1, false, false});
        QVERIFY(!apps::checkEntries(bad).isEmpty());
        bad = entries;
        bad.append({QStringLiteral("link"), 11, true, false});
        QVERIFY(apps::checkEntries(bad).contains(QStringLiteral("links")));
        bad = entries;
        bad.append({QStringLiteral("big.bin"), apps::kMaxUnpackedBytes, false, false});
        QVERIFY(apps::checkEntries(bad).contains(QStringLiteral("larger")));
        QVERIFY(apps::checkEntries({entries.at(2)}).contains(QStringLiteral("manifest")));
    }

    void installAndRemove()
    {
        if (QStandardPaths::findExecutable(QStringLiteral("zip")).isEmpty()
            || QStandardPaths::findExecutable(QStringLiteral("unzip")).isEmpty())
            QSKIP("zip/unzip not installed");
        QTemporaryDir home;
        qputenv("KONSOLOS_APPS_DIR", home.path().toLocal8Bit());
        const QString kpk = makeZip(QStringLiteral(KONSOLOS_EXAMPLE_DIR), home.filePath(QStringLiteral("hello.kpk")));
        QVERIFY(!kpk.isEmpty());

        AppRegistry r;
        QCOMPARE(r.apps().size(), 0);
        QVERIFY2(r.inspect(kpk), qPrintable(r.lastError()));
        QCOMPARE(r.pending().value(QStringLiteral("id")).toString(), QStringLiteral("io.github.zaryob.hello"));
        QVERIFY(r.pending().value(QStringLiteral("notifications")).toBool());
        QVERIFY(!r.pending().value(QStringLiteral("signed")).toBool());
        QVERIFY(!r.pending().value(QStringLiteral("update")).toBool());
        QSignalSpy installed(&r, &AppRegistry::installed);
        QVERIFY(r.confirm());
        QCOMPARE(installed.count(), 1);
        QCOMPARE(r.apps().size(), 1);
        const QVariantMap app = r.apps().first().toMap();
        QVERIFY(app.value(QStringLiteral("developer")).toBool());
        QVERIFY(app.value(QStringLiteral("broken")).toString().isEmpty());
        QVERIFY(QFile::exists(AppRegistry::appsRoot() + QStringLiteral("/io.github.zaryob.hello/qml/Main.qml")));
        QVERIFY(r.commandFor(QStringLiteral("io.github.zaryob.hello")).startsWith(QStringLiteral("konsolos-app-runner ")));
        // No staging folder is left behind.
        QCOMPARE(QDir(AppRegistry::stagingRoot()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 0);

        // Installing again is an update.
        QVERIFY(r.inspect(kpk));
        QVERIFY(r.pending().value(QStringLiteral("update")).toBool());
        r.cancel();
        QCOMPARE(QDir(AppRegistry::stagingRoot()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 0);

        // The guide for Katip is small; the messages of the last run go with the app.
        QFile guide(AppRegistry::appsRoot() + QStringLiteral("/io.github.zaryob.hello/agent.tr.md"));
        QVERIFY(guide.open(QIODevice::WriteOnly) && guide.write(QByteArray(9000, 'x')) == 9000);
        guide.close();
        r.refresh();
        QVERIFY(r.apps().first().toMap().value(QStringLiteral("broken")).toString().contains(QStringLiteral("agent.tr.md")));
        const QString log = app.value(QStringLiteral("log")).toString();
        QCOMPARE(log, home.filePath(QStringLiteral("app-logs/io.github.zaryob.hello.log")));
        QVERIFY(QDir().mkpath(QFileInfo(log).absolutePath()));
        QVERIFY(QFile(log).open(QIODevice::WriteOnly));

        QVERIFY(r.remove(QStringLiteral("io.github.zaryob.hello")));
        QVERIFY(!QFile::exists(log));
        QCOMPARE(r.apps().size(), 0);
        QVERIFY(!r.remove(QStringLiteral("../x")));
        qunsetenv("KONSOLOS_APPS_DIR");
    }

    void rejectsLinkPackages()
    {
        if (QStandardPaths::findExecutable(QStringLiteral("zip")).isEmpty())
            QSKIP("zip not installed");
        QTemporaryDir src, out;
        QDir().mkpath(src.filePath(QStringLiteral("qml")));
        QFile::copy(QStringLiteral(KONSOLOS_EXAMPLE_DIR "/manifest.toml"), src.filePath(QStringLiteral("manifest.toml")));
        QFile::copy(QStringLiteral(KONSOLOS_EXAMPLE_DIR "/icon.svg"), src.filePath(QStringLiteral("icon.svg")));
        QFile::copy(QStringLiteral(KONSOLOS_EXAMPLE_DIR "/qml/Main.qml"), src.filePath(QStringLiteral("qml/Main.qml")));
        QVERIFY(QFile::link(QStringLiteral("/etc/hostname"), src.filePath(QStringLiteral("secret"))));
        const QString kpk = makeZip(src.path(), out.filePath(QStringLiteral("bad.kpk")));
        apps::Unpacked u;
        QString err;
        QVERIFY(!apps::unpack(kpk, out.filePath(QStringLiteral("staging")), &u, &err));
        QVERIFY2(err.contains(QStringLiteral("links")), qPrintable(err));
    }

    void networkGate()
    {
        const QStringList hosts{QStringLiteral("api.example.dev")};
        QVERIFY(apps::hostAllowed(QUrl(QStringLiteral("https://api.example.dev/v1")), hosts));
        QVERIFY(apps::hostAllowed(QUrl(QStringLiteral("https://eu.api.example.dev/")), hosts));
        QVERIFY(!apps::hostAllowed(QUrl(QStringLiteral("https://example.dev/")), hosts));
        QVERIFY(!apps::hostAllowed(QUrl(QStringLiteral("https://api.example.dev.evil.com/")), hosts));
        QVERIFY(!apps::hostAllowed(QUrl(QStringLiteral("ftp://api.example.dev/")), hosts));
        QVERIFY(!apps::hostAllowed(QUrl(QStringLiteral("https://evilapi-example.dev/")), hosts));

        // A refused request fails without going anywhere.
        apps::GatedNetworkManager nam(hosts, nullptr);
        QNetworkReply *reply = nam.get(QNetworkRequest(QUrl(QStringLiteral("https://not-allowed.example/"))));
        QSignalSpy done(reply, &QNetworkReply::finished);
        QVERIFY(done.wait(2000));
        QCOMPARE(reply->error(), QNetworkReply::ContentAccessDenied);
        reply->deleteLater();
    }

    void importGate()
    {
        QTemporaryDir app;
        QDir().mkpath(app.filePath(QStringLiteral("qml")));
        const QString qt = QLibraryInfo::path(QLibraryInfo::QmlImportsPath);
        apps::ImportGate g(app.path(), qt);
        using T = QQmlAbstractUrlInterceptor;
        QVERIFY(g.allowed(QUrl::fromLocalFile(app.filePath(QStringLiteral("qml/Main.qml"))), T::QmlFile));
        QVERIFY(!g.allowed(QUrl::fromLocalFile(QStringLiteral("/etc/passwd")), T::UrlString));
        QVERIFY(!g.allowed(QUrl::fromLocalFile(app.filePath(QStringLiteral("../outside.qml"))), T::QmlFile));
        QVERIFY(g.allowed(QUrl(QStringLiteral("qrc:/qt/qml/Konsolos/UI/qmldir")), T::QmldirFile));
        QVERIFY(!g.allowed(QUrl(QStringLiteral("qrc:/qt/qml/Konsolos/Shell/qmldir")), T::QmldirFile));
        QVERIFY(g.allowed(QUrl(QStringLiteral("qrc:/qt/qml/Konsolos/UI.1.0/qmldir")), T::QmldirFile));
        QVERIFY(!g.allowed(QUrl(QStringLiteral("qrc:/qt/qml/Konsolos/UIX/qmldir")), T::QmldirFile));
        QVERIFY(!g.allowed(QUrl(QStringLiteral("qrc:/qt/qml/Konsolos/Files/qml/FilesApp.qml")), T::QmlFile));
        if (QFileInfo::exists(qt + QStringLiteral("/QtQuick/qmldir"))) {
            QVERIFY(g.allowed(QUrl::fromLocalFile(qt + QStringLiteral("/QtQuick/qmldir")), T::QmldirFile));
            QVERIFY(!g.allowed(QUrl::fromLocalFile(qt + QStringLiteral("/QtCore/qmldir")), T::QmldirFile));
            QVERIFY(g.allowed(QUrl::fromLocalFile(qt + QStringLiteral("/QtQml.6.8/qmldir")), T::QmldirFile));
            QVERIFY(!g.allowed(QUrl::fromLocalFile(qt + QStringLiteral("/QtQmlX/qmldir")), T::QmldirFile));
            QVERIFY(!g.allowed(QUrl::fromLocalFile(qt + QStringLiteral("/Qt/labs/folderlistmodel/qmldir")), T::QmldirFile));
        }
        QVERIFY(g.allowed(QUrl(QStringLiteral("https://api.example.dev/x.png")), T::UrlString));
    }

    void kappFiles()
    {
        QTemporaryDir root;
        const QString data = root.filePath(QStringLiteral("data"));
        KApp::Config c;
        c.id = QStringLiteral("io.example.t");
        c.name = QStringLiteral("T");
        c.dataDir = data;
        KApp::configure(c);
        KApp *a = KApp::instance();
        QVERIFY(a->writeText(QStringLiteral("notes/today.txt"), QStringLiteral("merhaba")));
        QCOMPARE(a->readText(QStringLiteral("notes/today.txt")), QStringLiteral("merhaba"));
        QVERIFY(a->exists(QStringLiteral("notes/today.txt")));
        QVERIFY(!a->writeText(QStringLiteral("../escape.txt"), QStringLiteral("x")));
        QVERIFY(!a->writeText(QStringLiteral("/tmp/x"), QStringLiteral("x")));
        QVERIFY(!a->writeText(QStringLiteral("documents/x.txt"), QStringLiteral("x")));   // no permission
        // A link inside the folder that points outside is refused.
        QVERIFY(QFile::link(root.path(), data + QStringLiteral("/out")));
        QVERIFY(!a->writeText(QStringLiteral("out/x.txt"), QStringLiteral("x")));
        QVERIFY(!QFile::exists(root.filePath(QStringLiteral("x.txt"))));
        QVERIFY(!a->notify(QStringLiteral("hi")));   // no permission
        QVERIFY(a->remove(QStringLiteral("notes/today.txt")));
    }
};

QTEST_MAIN(AppsTest)
#include "tst_apps.moc"
