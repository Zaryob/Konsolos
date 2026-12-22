#include <QFile>
#include <QTest>

#include "storedata.h"

using namespace konsolosstore;

class StoreTest : public QObject
{
    Q_OBJECT

private slots:
    void search()
    {
        const auto summaries = parseSearch(QStringLiteral(
            "htop - interactive processes viewer\nx-y - a tool - with a dash\nbroken line\n"));
        QCOMPARE(summaries.size(), 2);
        QCOMPARE(summaries.value(QStringLiteral("x-y")), QStringLiteral("a tool - with a dash"));
    }

    void picks()
    {
        QFile file(QStringLiteral(STORE_DATA_DIR "/picks.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto items = parsePicks(file.readAll(),
                                      {{QStringLiteral("nethack-console"), QStringLiteral("dungeon crawl")},
                                       {QStringLiteral("htop"), QStringLiteral("processes")}});
        QCOMPARE(items.size(), 2);    // the others are not in this package source
        QCOMPARE(items.at(0).command, QStringLiteral("nethack"));
        QCOMPARE(items.at(1).command, QStringLiteral("htop"));
        QVERIFY(items.at(0).pick && !items.at(0).graphical);
    }

    void installed()
    {
        const auto names = parseInstalled(QStringLiteral("ii \thtop\nrc \tgone\nhi \theld\nun \tnever\n"));
        QCOMPARE(names, QSet<QString>({QStringLiteral("htop"), QStringLiteral("held")}));
    }

    void categories()
    {
        QCOMPARE(categoryFor({QStringLiteral("Education"), QStringLiteral("Game")}), QStringLiteral("games"));
        QCOMPARE(categoryFor({QStringLiteral("AudioVideo")}), QStringLiteral("media"));
        QCOMPARE(categoryFor({}), QStringLiteral("utilities"));
    }

    void show()
    {
        const auto details = parseShow(QStringLiteral(
            "Package: demo\nVersion: 1.2-3\nInstalled-Size: 3001\nDepends: libc6,\n libdemo\n"
            "Description-en: a demo\n First line\n goes on.\n .\n Second:\n  - item\n"
            "Description-md5: 00\nHomepage: https://example.org\n\nPackage: demo\nVersion: 0.9\n"));
        QCOMPARE(details.version, QStringLiteral("1.2-3"));
        QCOMPARE(details.installedSize, qint64(3001) * 1024);
        QCOMPARE(details.homepage, QStringLiteral("https://example.org"));
        QCOMPARE(details.description, QStringLiteral("First line goes on.\n\nSecond:\n- item"));
    }

    void downloads()
    {
        const auto size = parseUris(QStringLiteral(
            "'http://deb.example.org/a.deb' a_1%2b2.deb 612280 MD5Sum:00\n"
            "'http://deb.example.org/b.deb' b.deb 1000 SHA256:00\n"));
        QCOMPARE(size.bytes, qint64(613280));
        QCOMPARE(size.packages, 2);
    }

    void removals()
    {
        const QString output = QStringLiteral("NOTE: simulation\nRemv app [1.0]\nRemv plugin [1.0] [other ]\n");
        QCOMPARE(parseAlsoRemoved(output, QStringLiteral("app")), QStringList{QStringLiteral("plugin")});
        QVERIFY(parseAlsoRemoved(QStringLiteral("Remv app [1.0]\n"), QStringLiteral("app")).isEmpty());
    }

    void desktopEntry()
    {
        const auto entry = parseDesktopEntry(QStringLiteral(
            "[Desktop Entry]\nName=Demo\nExec=demo --open %U\nTerminal=true\n"
            "[Desktop Action New]\nExec=demo --new\n"));
        QCOMPARE(entry.exec, QStringLiteral("demo --open"));
        QVERIFY(entry.terminal);
    }

    void programs()
    {
        const QString list = QStringLiteral("/.\n/usr/games/nethack\n/usr/share/doc/nethack\n");
        QCOMPARE(programFrom(list, QStringLiteral("nethack-console")), QStringLiteral("nethack"));
        QVERIFY(programFrom(QStringLiteral("/usr/bin/a\n/usr/bin/b\n"), QStringLiteral("c")).isEmpty());
    }

    void order()
    {
        StoreItem app;
        app.package = app.name = QStringLiteral("cmus");
        app.summary = QStringLiteral("console music player");
        app.category = QStringLiteral("media");
        StoreItem library;
        library.package = library.name = QStringLiteral("libcmus-dev");
        QVERIFY(searchScore(app, QStringLiteral("cmus")) > searchScore(library, QStringLiteral("cmus")));
        QVERIFY(searchScore(app, QStringLiteral("music")) > 0);
        QCOMPARE(searchScore(app, QStringLiteral("office")), 0);
        // The words may stand apart, but all of them have to be there.
        StoreItem photos;
        photos.package = photos.name = QStringLiteral("shotwell");
        photos.summary = QStringLiteral("organizer for photos and videos");
        QVERIFY(searchScore(photos, QStringLiteral("photo organizer")) > 0);
        QVERIFY(searchScore(photos, QStringLiteral("photo organizer")) < searchScore(photos, QStringLiteral("organizer")));
        QCOMPARE(searchScore(photos, QStringLiteral("photo printer")), 0);
    }
};

QTEST_GUILESS_MAIN(StoreTest)
#include "tst_store.moc"
