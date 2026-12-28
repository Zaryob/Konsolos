// Cheat codes: the file in RetroArch's format, what the core gets, and the screen.
#include "cheat_list.h"
#include "session.h"

#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest>

using konsolos::Cheat;
using konsolos::CheatList;

class CheatsTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    static quint32 seen(Session &session)
    {
        konsolos::VideoFrame frame;
        session.runOnEmuThread([&] { session.host().grabFrame(frame); });
        return frame.pixels.size() > 8 ? frame.pixels[8] & 0xffffff : 0xffffffff;
    }

    // Rows made by a Repeater are children of the item, not of the object.
    static QQuickItem *itemNamed(QQuickItem *root, const QString &name)
    {
        if (root->objectName() == name)
            return root;
        for (QQuickItem *child : root->childItems()) {
            if (QQuickItem *hit = itemNamed(child, name))
                return hit;
        }
        return nullptr;
    }

private slots:
    void initTestCase()
    {
        qputenv("KONSOLOS_DATA_DIR", m_dir.filePath(QStringLiteral("data")).toUtf8());
        qputenv("KONSOLOS_CONFIG_DIR", m_dir.filePath(QStringLiteral("config")).toUtf8());
    }

    void readsAndWritesTheFile()
    {
        const QByteArray file = "cheats = 4\r\n\r\n"
                                "cheat0_desc = \"Infinite \\ lives\"\r\ncheat0_code = \"SXIOPO+ABC\"\r\ncheat0_enable = false\r\n"
                                "cheat1_desc = \"Only for RetroArch\"\ncheat1_enable = true\ncheat1_address = \"12\"\n"
                                "cheat2_enable = true\ncheat2_code = 7E0DBF:63\ncheat2_rumble_value = \"3\"\n"
                                "cheat9999999_code = \"X\"\nnonsense\n";
        const QList<Cheat> cheats = CheatList::parse(file);
        QCOMPARE(cheats.size(), 2);
        QCOMPARE(cheats[0].name, QStringLiteral("Infinite \\ lives"));
        QCOMPARE(cheats[0].code, QStringLiteral("SXIOPO+ABC"));
        QVERIFY(!cheats[0].on);
        QCOMPARE(cheats[1].code, QStringLiteral("7E0DBF:63"));
        QVERIFY(cheats[1].on);
        const QList<Cheat> again = CheatList::parse(CheatList::print(cheats));
        QCOMPARE(again.size(), 2);
        QCOMPARE(again[1].rest, cheats[1].rest);
        QCOMPARE(again[0].name, cheats[0].name);
        QVERIFY(CheatList::parse("").isEmpty());
    }

    void besideTheGame()
    {
        const QString games = m_dir.filePath(QStringLiteral("games/nes"));
        QVERIFY(QDir().mkpath(games + QStringLiteral("/cheats")));
        const QString cht = games + QStringLiteral("/cheats/My Game (Test).cht");
        QFile file(cht);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("cheats = 1\ncheat0_desc = \"One\"\ncheat0_code = \"10\"\ncheat0_enable = false\n");
        file.close();

        const QString data = m_dir.filePath(QStringLiteral("data"));
        CheatList list;
        list.open(data, QStringLiteral("nes"), QStringLiteral("My Game (Test)"), games + QStringLiteral("/My Game (Test).nes"));
        QCOMPARE(list.cheats().size(), 1);
        QVERIFY(!list.add(QStringLiteral("Empty"), QStringLiteral("  + ")));
        QVERIFY(list.add(QStringLiteral("Say \"hi\""), QStringLiteral(" sxiopo , abc\n")));
        QCOMPARE(list.cheats()[1].code, QStringLiteral("SXIOPO+ABC"));
        QCOMPARE(list.active(), 1);

        // From now on the user's own file counts, and the one beside the game is as it was.
        CheatList again;
        again.open(data, QStringLiteral("nes"), QStringLiteral("My Game (Test)"), games + QStringLiteral("/My Game (Test).nes"));
        QCOMPARE(again.cheats().size(), 2);
        QCOMPARE(again.cheats()[1].name, QStringLiteral("Say 'hi'"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().startsWith("cheats = 1"));
        // Another system with a game of the same name has nothing.
        again.open(data, QStringLiteral("snes"), QStringLiteral("My Game (Test)"), QStringLiteral("/nowhere/x.sfc"));
        QVERIFY(again.cheats().isEmpty());
    }

    void onTheScreen()
    {
        {
            Session session;
            QVERIFY(session.loadInputMap(QStringLiteral(":/KonsolosRetro/config/input.json")));
            session.setSystemId(QStringLiteral("nes"));
            QString error;
            QVERIFY2(session.start(QStringLiteral(KONSOLOS_TEST_CORE), QString(), &error), qPrintable(error));
            session.pause();

            QQuickView view;
            view.engine()->addImportPath(QStringLiteral("qrc:/"));
            view.setInitialProperties({{QStringLiteral("session"), QVariant::fromValue(&session)}});
            view.setResizeMode(QQuickView::SizeRootObjectToView);
            view.resize(640, 480);
            view.loadFromModule("KonsolosRetro", "PauseOverlay");
            QVERIFY2(view.rootObject(), qPrintable(view.errors().value(0).toString()));
            view.show();
            view.requestActivate();
            QVERIFY(QTest::qWaitForWindowActive(&view));
            QQuickItem *menu = view.rootObject();
            menu->forceActiveFocus();
            QObject *screen = menu->findChild<QObject *>(QStringLiteral("cheatsScreen"));
            QVERIFY(screen);
            const auto shot = [&](const char *name) {
                if (const QString dir = qEnvironmentVariable("KONSOLOS_SHOTS"); !dir.isEmpty())
                    view.grabWindow().save(dir + QLatin1Char('/') + QLatin1String(name));
            };
            // Letters come with the codes of the keys, as on the device.
            const auto type = [&](char letter, quint32 evdev) {
                for (const QEvent::Type kind : {QEvent::KeyPress, QEvent::KeyRelease}) {
                    QKeyEvent event(kind, Qt::Key(QChar::toUpper(uint(letter))), Qt::NoModifier,
                                    evdev + quint32(konsolosScancodeOffset()), 0, 0, QString(QLatin1Char(letter)));
                    if (!session.handleKey(&event))
                        QCoreApplication::sendEvent(&view, &event);
                }
            };
            menu->setProperty("inSettings", true);
            menu->setProperty("currentRow", 1);
            QTest::keyClick(&view, Qt::Key_Return);
            QVERIFY(menu->property("inCheats").toBool());
            QCOMPARE(screen->property("entries").toList().size(), 1);

            // The form: letters that are buttons elsewhere are letters here.
            type('a', 30);
            QVERIFY(screen->property("adding").toBool());
            type('a', 30);
            type('b', 48);
            type('x', 45);
            QVERIFY(screen->property("adding").toBool());
            auto *name = itemNamed(menu, QStringLiteral("field0"));
            QVERIFY(name && name->hasActiveFocus());
            QCOMPARE(name->property("text").toString(), QStringLiteral("abx"));
            QTest::keyClick(&view, Qt::Key_Down);
            QTest::keyClick(&view, Qt::Key_Down);
            QTest::keyClick(&view, Qt::Key_Return);   // no code yet
            QVERIFY(screen->property("adding").toBool());
            shot("hile-ekle.png");
            QVERIFY(itemNamed(menu, QStringLiteral("field1"))->hasActiveFocus());
            type('4', 5);
            type('0', 11);
            QTest::keyClick(&view, Qt::Key_Return);
            QTest::keyClick(&view, Qt::Key_Return);
            QVERIFY(!screen->property("adding").toBool());
            QCOMPARE(session.activeCheats(), 1);
            QVERIFY(session.addCheat(QStringLiteral("Second"), QStringLiteral("2")));
            screen->metaObject()->invokeMethod(screen, "refresh");
            shot("hileler.png");

            session.resume();
            QTRY_COMPARE(seen(session), 0x42u);
            session.pause();
            view.requestActivate();
            QTest::keyClick(&view, Qt::Key_Up);
            QTest::keyClick(&view, Qt::Key_Up);
            QCOMPARE(screen->property("currentRow").toInt(), 1);

            // Off, and gone only after asking.
            QTest::keyClick(&view, Qt::Key_Return);
            QCOMPARE(session.activeCheats(), 1);
            type('x', 45);
            QCOMPARE(session.cheats().size(), 2);
            type('x', 45);
            QCOMPARE(session.cheats().size(), 1);
            QTest::keyClick(&view, Qt::Key_Escape);
            QVERIFY(!menu->property("inCheats").toBool());
            QVERIFY(menu->property("inSettings").toBool());
        }
        // The next time the game starts with it.
        Session session;
        session.setSystemId(QStringLiteral("nes"));
        QString error;
        QVERIFY(session.start(QStringLiteral(KONSOLOS_TEST_CORE), QString(), &error));
        QCOMPARE(session.activeCheats(), 1);
        QTRY_COMPARE(seen(session), 0x40u);
    }
};

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QGuiApplication app(argc, argv);
    CheatsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "cheats_test.moc"
