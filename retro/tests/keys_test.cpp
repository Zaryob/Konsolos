// The key layout in layers, and the screen that changes it, up to the core.
#include "input_mapper.h"
#include "key_layout.h"
#include "session.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest>

#include <cstring>

using konsolos::KeyLayout;

namespace {

uint32_t code(const char *name)
{
    uint32_t value = 0;
    return konsolos::evdevCodeFromName(name, &value) ? value : 0;
}

KeyLayout::Map builtIn()
{
    QFile file(QStringLiteral(KONSOLOS_INPUT_JSON));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    KeyLayout::Map map;
    const QJsonObject keys = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("keys")).toObject();
    for (auto it = keys.begin(); it != keys.end(); ++it)
        map[code(it.key().toUtf8().constData())] = it.value().toString().toStdString();
    return map;
}

} // namespace

class KeysTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QString path() const { return m_dir.filePath(QStringLiteral("retro/buttons.json")); }

private slots:
    void init()
    {
        QFile::remove(path());
        QFile::remove(m_dir.filePath(QStringLiteral("konsolos.conf")));
        qputenv("KONSOLOS_CONFIG_DIR", m_dir.path().toUtf8());
    }

    void whatSuitsTheSystem()
    {
        KeyLayout layout;
        layout.setBase(builtIn(), false);
        layout.open(path(), QStringLiteral("snes"), {});
        QVERIFY(layout.map(KeyLayout::Game) == builtIn());
        QCOMPARE(layout.arrows(KeyLayout::Game), QStringLiteral("stick"));

        layout.open(path(), QStringLiteral("n64"), {});
        QCOMPARE(layout.map(KeyLayout::Game)[code("KEY_L")], std::string("L2"));
        QCOMPARE(layout.map(KeyLayout::Game)[code("KEY_B")], std::string("B"));
        QVERIFY(!layout.changed(KeyLayout::System));
        layout.open(path(), QStringLiteral("psp"), {});
        QCOMPARE(layout.arrows(KeyLayout::Game), QStringLiteral("both"));

        // Someone who wrote an input.json gets exactly that.
        layout.setBase(builtIn(), true);
        layout.open(path(), QStringLiteral("n64"), {});
        QVERIFY(layout.map(KeyLayout::Game) == builtIn());

        // Every button of a preset exists, and no key of it is one that cannot be changed.
        for (const char *system : {"n64", "dreamcast", "wswan"}) {
            layout.setBase({}, false);
            layout.open(path(), QString::fromLatin1(system), {});
            const KeyLayout::Map map = layout.map(KeyLayout::System);
            QVERIFY(!map.empty());
            for (const auto &[key, button] : map)
                QVERIFY2(KeyLayout::canBeAssigned(key) && konsolos::isButtonName(button), button.c_str());
        }
    }

    void changesPlacesAndIsKept()
    {
        KeyLayout layout;
        layout.setBase(builtIn(), false);
        layout.open(path(), QStringLiteral("psp"), QStringLiteral("One"));
        auto done = layout.assign(KeyLayout::System, "A", code("KEY_B"));
        QVERIFY(done.ok);
        QCOMPARE(done.otherKey, code("KEY_A"));
        QCOMPARE(done.otherButton, std::string("B"));
        // One game on top of its system.
        done = layout.assign(KeyLayout::Game, "X", code("KEY_SPACE"));
        QVERIFY(done.ok && !done.otherKey);
        layout.setArrows(KeyLayout::Game, QStringLiteral("dir"));

        // What cannot be given away
        for (const char *key : {"KEY_PAUSE", "KEY_SYSRQ", "KEY_ESC", "KEY_UP", "KEY_LEFT"})
            QVERIFY(!layout.assign(KeyLayout::Game, "X", code(key)).ok);
        QVERIFY(!layout.assign(KeyLayout::Game, "NOTHING", code("KEY_Q")).ok);
        QVERIFY(!layout.assign(KeyLayout::Game, "X", 999).ok);

        KeyLayout again;
        again.setBase(builtIn(), false);
        again.open(path(), QStringLiteral("psp"), QStringLiteral("One"));
        auto map = again.map(KeyLayout::Game);
        QCOMPARE(map[code("KEY_B")], std::string("A"));
        QCOMPARE(map[code("KEY_A")], std::string("B"));
        QCOMPARE(map[code("KEY_SPACE")], std::string("X"));
        QCOMPARE(map[code("KEY_X")], std::string());
        QCOMPARE(again.map(KeyLayout::System)[code("KEY_X")], std::string("X"));
        QCOMPARE(again.arrows(KeyLayout::Game), QStringLiteral("dir"));
        QCOMPARE(again.arrows(KeyLayout::System), QStringLiteral("both"));

        // Another game has the system's, another system neither.
        again.open(path(), QStringLiteral("psp"), QStringLiteral("Two"));
        QCOMPARE(again.map(KeyLayout::Game)[code("KEY_B")], std::string("A"));
        QCOMPARE(again.map(KeyLayout::Game)[code("KEY_X")], std::string("X"));
        again.open(path(), QStringLiteral("snes"), QStringLiteral("One"));
        QVERIFY(again.map(KeyLayout::Game) == builtIn());

        // Back, one layer at a time
        layout.reset(KeyLayout::Game);
        QCOMPARE(layout.map(KeyLayout::Game)[code("KEY_X")], std::string("X"));
        QCOMPARE(layout.map(KeyLayout::Game)[code("KEY_B")], std::string("A"));
        layout.reset(KeyLayout::System);
        QVERIFY(layout.map(KeyLayout::Game) == builtIn());
        // Giving a button its old key back leaves nothing to keep.
        layout.assign(KeyLayout::System, "A", code("KEY_B"));
        layout.assign(KeyLayout::System, "A", code("KEY_A"));
        QVERIFY(!layout.changed(KeyLayout::System));
    }

    void damagedFile()
    {
        QVERIFY(QDir().mkpath(QFileInfo(path()).path()));
        QFile file(path());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{ not json");
        file.close();
        KeyLayout layout;
        layout.setBase(builtIn(), false);
        layout.open(path(), QStringLiteral("nes"), {});
        QVERIFY(layout.map(KeyLayout::Game) == builtIn());
        layout.assign(KeyLayout::System, "A", code("KEY_B"));
        QVERIFY(QFile::exists(path() + QStringLiteral(".damaged")));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(QJsonDocument::fromJson(file.readAll()).isObject());
    }

    // The menu of a running game: Tuşlar, a button, the new key; then the game sees it.
    void onTheScreen()
    {
        Session session;
        QVERIFY(session.loadInputMap(QStringLiteral(":/KonsolosRetro/config/input.json")));
        session.setSystemId(QStringLiteral("psp"));
        QString error;
        QVERIFY2(session.start(QStringLiteral(KONSOLOS_TEST_CORE), QString(), &error), qPrintable(error));
        session.pause();

        QQuickView view;
        view.engine()->addImportPath(QStringLiteral("qrc:/"));
        view.setInitialProperties({{QStringLiteral("session"), QVariant::fromValue(&session)},
                                   {QStringLiteral("systemName"), QStringLiteral("PSP")}});
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(640, 480);
        view.loadFromModule("KonsolosRetro", "PauseOverlay");
        QVERIFY2(view.rootObject(), qPrintable(view.errors().value(0).toString()));
        view.show();
        QQuickItem *menu = view.rootObject();
        menu->forceActiveFocus();
        QObject *screen = menu->findChild<QObject *>(QStringLiteral("keysScreen"));
        QVERIFY(screen);

        const auto press = [&](const char *name) {
            for (const QEvent::Type type : {QEvent::KeyPress, QEvent::KeyRelease}) {
                QKeyEvent event(type, 0, Qt::NoModifier, code(name) + quint32(konsolosScancodeOffset()), 0, 0);
                if (!session.handleKey(&event))
                    QCoreApplication::sendEvent(&view, &event);
            }
        };
        const auto rowOf = [&](const QString &label) {
            const QVariantList rows = screen->property("entries").toList();
            for (int i = 0; i < rows.size(); ++i) {
                if (rows[i].toMap().value(QStringLiteral("label")).toString() == label)
                    return i;
            }
            return -1;
        };
        const auto goTo = [&](int row) {
            for (int i = 0; i < 30 && screen->property("currentRow").toInt() != row; ++i)
                press("KEY_DOWN");
            return screen->property("currentRow").toInt() == row;
        };
        const auto valueOf = [&](const QString &label) {
            return screen->property("entries").toList().value(rowOf(label)).toMap().value(QStringLiteral("value")).toString();
        };

        menu->setProperty("inSettings", true);
        menu->setProperty("currentRow", 0);
        press("KEY_A");
        QVERIFY(menu->property("inKeys").toBool());
        QVERIFY(rowOf(QStringLiteral("Jump")) > 0);
        QCOMPARE(valueOf(QStringLiteral("Jump")), QStringLiteral("A"));

        // START leaves it as it is, and so does a key that cannot be given.
        QVERIFY(goTo(rowOf(QStringLiteral("Jump"))));
        press("KEY_A");
        QCOMPARE(screen->property("waiting").toString(), QStringLiteral("A"));
        press("KEY_UP");
        QCOMPARE(screen->property("waiting").toString(), QStringLiteral("A"));
        press("KEY_PAUSE");
        QCOMPARE(screen->property("waiting").toString(), QString());
        QVERIFY(!QFile::exists(path()));

        // B jumps now, and A runs.
        press("KEY_A");
        press("KEY_B");
        QCOMPARE(screen->property("waiting").toString(), QString());
        QCOMPARE(valueOf(QStringLiteral("Jump")), QStringLiteral("B"));
        QCOMPARE(valueOf(QStringLiteral("Run")), QStringLiteral("A"));
        QVERIFY(QFile::exists(path()));
        if (const QByteArray shot = qgetenv("KONSOLOS_KEYS_SHOT"); !shot.isEmpty())
            view.grabWindow().save(QString::fromLocal8Bit(shot));

        // The menu keeps its own: B still goes back.
        press("KEY_B");
        QVERIFY(!menu->property("inKeys").toBool());
        QVERIFY(menu->property("inSettings").toBool());
        press("KEY_DOWN");
        QCOMPARE(menu->property("currentRow").toInt(), 1);

        const auto jumps = [&](const char *name) {
            const auto counter = [&] {
                const auto memory = session.host().memoryData(RETRO_MEMORY_SAVE_RAM);
                unsigned value = 0;
                std::memcpy(&value, memory.data(), sizeof value);
                return value;
            };
            session.resume();
            QTest::qWait(100);
            const unsigned before = counter();
            QKeyEvent down(QEvent::KeyPress, 0, Qt::NoModifier, code(name) + quint32(konsolosScancodeOffset()), 0, 0);
            QKeyEvent up(QEvent::KeyRelease, 0, Qt::NoModifier, code(name) + quint32(konsolosScancodeOffset()), 0, 0);
            session.handleKey(&down);
            QTest::qWait(150);
            session.handleKey(&up);
            QTest::qWait(50);
            const unsigned after = counter();
            session.pause();
            return after != before;
        };
        QVERIFY(jumps("KEY_B"));
        QVERIFY(!jumps("KEY_A"));

        // Back to how it was; it asks once.
        menu->setProperty("currentRow", 0);
        press("KEY_A");
        QVERIFY(goTo(int(screen->property("entries").toList().size()) - 1));
        press("KEY_A");
        QCOMPARE(valueOf(QStringLiteral("Jump")), QStringLiteral("B"));
        press("KEY_A");
        QCOMPARE(valueOf(QStringLiteral("Jump")), QStringLiteral("A"));
        QVERIFY(jumps("KEY_A"));
        QVERIFY(!jumps("KEY_B"));
    }
};

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QGuiApplication app(argc, argv);
    KeysTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "keys_test.moc"
