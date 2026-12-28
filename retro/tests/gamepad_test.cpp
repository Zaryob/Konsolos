// A controller, from SDL to what the core sees and to the screens.
#include "app_controller.h"
#include "libretro.h"
#include "session.h"
#include "ui_setup.h"

#include <QDir>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QtTest>

#define SDL_MAIN_HANDLED
#include <SDL.h>

namespace {

constexpr int kDown = 1, kUp = 0;

struct VirtualPad {
    int index = -1;
    SDL_JoystickID instance = -1;
    SDL_Joystick *stick = nullptr;

    bool plug(const char *name)
    {
        SDL_VirtualJoystickDesc desc;
        SDL_zero(desc);
        desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        desc.naxes = SDL_CONTROLLER_AXIS_MAX;
        desc.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
        desc.name = name;
        index = SDL_JoystickAttachVirtualEx(&desc);
        if (index < 0)
            return false;
        instance = SDL_JoystickGetDeviceInstanceID(index);
        stick = SDL_JoystickOpen(index);
        // At rest a trigger is all the way down on the axis.
        axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_MIN_SINT16);
        axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, SDL_MIN_SINT16);
        return stick != nullptr;
    }
    void pull()
    {
        SDL_JoystickClose(stick);
        for (int i = 0; i < SDL_NumJoysticks(); ++i) {
            if (SDL_JoystickGetDeviceInstanceID(i) == instance)
                SDL_JoystickDetachVirtual(i);
        }
    }
    void button(int b, int state) { SDL_JoystickSetVirtualButton(stick, b, Uint8(state)); }
    void axis(int a, int value) { SDL_JoystickSetVirtualAxis(stick, a, Sint16(value)); }
};

} // namespace

class GamepadTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    static quint32 bit(unsigned id) { return 1u << id; }

    // What the core saw in its latest frame.
    static quint32 pixel(AppController &app, int n)
    {
        konsolos::VideoFrame frame;
        bool have = false;
        app.session()->runOnEmuThread([&] { have = app.session()->host().grabFrame(frame); });
        return have ? frame.pixels[size_t(n)] & 0xffffff : 0xffffffff;
    }

private slots:
    void initTestCase()
    {
        for (const char *name : {"DATA", "CONFIG", "GAMES"}) {
            const QString path = m_dir.filePath(QString::fromLatin1(name));
            QVERIFY(QDir().mkpath(path));
            qputenv((QByteArray("KONSOLOS_") + name + "_DIR").constData(), path.toUtf8());
        }
        const QString cores = m_dir.filePath(QStringLiteral("cores"));
        QVERIFY(QDir().mkpath(cores));
        qputenv("KONSOLOS_CORE_DIRS", cores.toUtf8());
        qputenv("KONSOLOS_EMULATOR_TOOL", "/bin/false");
        QVERIFY(QFile::copy(QStringLiteral(KONSOLOS_TEST_CORE), cores + QStringLiteral("/konsolos_test_libretro.so")));
    }

    void playsAndMovesTheMenus()
    {
        AppController app(true);
        QQmlApplicationEngine engine;
        QQuickWindow *window = setupUi(engine, app);
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowActive(window));
        QSignalSpy notices(&app, &AppController::notice);

        app.startGamepads();
        VirtualPad first, second;
        QVERIFY2(first.plug("Test Pad"), SDL_GetError());
        QTRY_COMPARE(app.gamepads()->count(), 1);
        QVERIFY(notices.last().first().toString().contains(QStringLiteral("Test Pad")));
        QVERIFY(second.plug("Second Pad"));
        QTRY_COMPARE(app.gamepads()->count(), 2);

        const QVariantMap game{{QStringLiteral("corePath"), m_dir.filePath(QStringLiteral("cores/konsolos_test_libretro.so"))},
                               {QStringLiteral("path"), QStringLiteral(__FILE__)},
                               {QStringLiteral("system"), QStringLiteral("nes")}};
        QVERIFY(app.play(game));

        // By position: the right one is A on a Super Nintendo controller.
        first.button(SDL_CONTROLLER_BUTTON_B, kDown);
        QTRY_COMPARE(pixel(app, 2), bit(RETRO_DEVICE_ID_JOYPAD_A));
        first.button(SDL_CONTROLLER_BUTTON_B, kUp);
        QTRY_COMPARE(pixel(app, 2), 0u);
        first.button(SDL_CONTROLLER_BUTTON_A, kDown);
        first.axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_MAX_SINT16);
        QTRY_COMPARE(pixel(app, 2), bit(RETRO_DEVICE_ID_JOYPAD_B) | bit(RETRO_DEVICE_ID_JOYPAD_L2));
        first.button(SDL_CONTROLLER_BUTTON_A, kUp);
        first.axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_MIN_SINT16);
        QTRY_COMPARE(pixel(app, 2), 0u);

        // The NES has no stick: it moves the arrows, and lets go of them.
        first.axis(SDL_CONTROLLER_AXIS_LEFTX, SDL_MIN_SINT16);
        QTRY_COMPARE(pixel(app, 2), bit(RETRO_DEVICE_ID_JOYPAD_LEFT));
        first.axis(SDL_CONTROLLER_AXIS_LEFTX, 0);
        QTRY_COMPARE(pixel(app, 2), 0u);

        // The second controller is player 2 and nobody else.
        second.button(SDL_CONTROLLER_BUTTON_DPAD_UP, kDown);
        QTRY_COMPARE(pixel(app, 3), bit(RETRO_DEVICE_ID_JOYPAD_UP));
        QCOMPARE(pixel(app, 2), 0u);

        // SELECT and START: the menu. What was held is let go in the game.
        first.button(SDL_CONTROLLER_BUTTON_BACK, kDown);
        first.button(SDL_CONTROLLER_BUTTON_START, kDown);
        QTRY_VERIFY(app.session()->paused());
        first.button(SDL_CONTROLLER_BUTTON_BACK, kUp);
        first.button(SDL_CONTROLLER_BUTTON_START, kUp);
        second.button(SDL_CONTROLLER_BUTTON_DPAD_UP, kUp);
        QTest::qWait(60);
        QObject *menu = window->findChild<QObject *>(QStringLiteral("pauseOverlay"));
        QVERIFY(menu);
        QCOMPARE(menu->property("currentRow").toInt(), 0);
        first.button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, kDown);
        QTRY_COMPARE(menu->property("currentRow").toInt(), 1);
        // Held, it goes on.
        QTRY_VERIFY(menu->property("currentRow").toInt() >= 3);
        first.button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, kUp);
        QTest::qWait(60);
        const int row = menu->property("currentRow").toInt();
        QTest::qWait(250);
        QCOMPARE(menu->property("currentRow").toInt(), row);
        first.axis(SDL_CONTROLLER_AXIS_LEFTY, SDL_MIN_SINT16);
        QTRY_COMPARE(menu->property("currentRow").toInt(), row - 1);
        first.axis(SDL_CONTROLLER_AXIS_LEFTY, 0);

        // The right button is B here: back to the game.
        first.button(SDL_CONTROLLER_BUTTON_B, kDown);
        QTRY_VERIFY(!app.session()->paused());
        first.button(SDL_CONTROLLER_BUTTON_B, kUp);
        QTest::qWait(60);
        QCOMPARE(pixel(app, 2), 0u);
        QCOMPARE(pixel(app, 3), 0u);

        // Player 2 can open the menu as well; the middle button closes it.
        second.button(SDL_CONTROLLER_BUTTON_START, kDown);
        second.button(SDL_CONTROLLER_BUTTON_BACK, kDown);
        QTRY_VERIFY(app.session()->paused());
        second.button(SDL_CONTROLLER_BUTTON_START, kUp);
        second.button(SDL_CONTROLLER_BUTTON_BACK, kUp);
        first.button(SDL_CONTROLLER_BUTTON_GUIDE, kDown);
        QTRY_VERIFY(!app.session()->paused());
        first.button(SDL_CONTROLLER_BUTTON_GUIDE, kUp);

        // Its battery is empty while a button is held: the game stops, nothing stays pressed,
        // and the other controller keeps its place.
        first.button(SDL_CONTROLLER_BUTTON_B, kDown);
        QTRY_COMPARE(pixel(app, 2), bit(RETRO_DEVICE_ID_JOYPAD_A));
        first.pull();
        QTRY_COMPARE(app.gamepads()->count(), 1);
        QVERIFY(app.session()->paused());
        app.session()->resume();
        QTest::qWait(60);
        QCOMPARE(pixel(app, 2), 0u);
        second.button(SDL_CONTROLLER_BUTTON_X, kDown);
        QTRY_COMPARE(pixel(app, 3), bit(RETRO_DEVICE_ID_JOYPAD_Y));
        second.button(SDL_CONTROLLER_BUTTON_X, kUp);

        app.session()->saveAndQuit();
        QTRY_VERIFY(app.session() == nullptr);
        second.pull();
        QTRY_COMPARE(app.gamepads()->count(), 0);
    }

    // A system with a stick gets the stick, and the arrows of the controller stay arrows.
    void sticks()
    {
        AppController app(true);
        QQmlApplicationEngine engine;
        QQuickWindow *window = setupUi(engine, app);
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowActive(window));
        app.startGamepads();
        VirtualPad pad;
        QVERIFY(pad.plug("Stick Pad"));
        QTRY_COMPARE(app.gamepads()->count(), 1);
        const QVariantMap game{{QStringLiteral("corePath"), m_dir.filePath(QStringLiteral("cores/konsolos_test_libretro.so"))},
                               {QStringLiteral("path"), QStringLiteral(__FILE__)},
                               {QStringLiteral("system"), QStringLiteral("n64")}};
        QVERIFY(app.play(game));

        pad.axis(SDL_CONTROLLER_AXIS_LEFTX, 16000);
        QTRY_COMPARE(qint16(pixel(app, 4)), qint16(16000));
        QCOMPARE(pixel(app, 2), 0u);
        pad.axis(SDL_CONTROLLER_AXIS_RIGHTY, SDL_MIN_SINT16);
        QTRY_COMPARE(qint16(pixel(app, 7)), qint16(-32767));
        pad.axis(SDL_CONTROLLER_AXIS_LEFTX, 900);   // a worn stick at rest
        QTRY_COMPARE(pixel(app, 4), 0u);
        pad.button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, kDown);
        QTRY_COMPARE(pixel(app, 2), bit(RETRO_DEVICE_ID_JOYPAD_LEFT));
        QCOMPARE(pixel(app, 4), 0u);
        pad.button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, kUp);
        QTRY_COMPARE(pixel(app, 2), 0u);
        app.session()->saveAndQuit();
        QTRY_VERIFY(app.session() == nullptr);
        pad.pull();
    }
};

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QGuiApplication app(argc, argv);
    GamepadTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "gamepad_test.moc"
