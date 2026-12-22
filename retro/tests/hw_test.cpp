// End-to-end test of a GPU core. Skipped with code 77 without an OpenGL ES 3 context.
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QThread>
#include <QSGRendererInterface>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "retro_view.h"
#include "session.h"
#include "ui_setup.h"

namespace {

int g_failures = 0;

void check(bool ok, const char *what)
{
    if (!ok) {
        ++g_failures;
        std::fprintf(stderr, "hw_test: FAILED: %s\n", what);
    }
}

void pump(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        QThread::msleep(1);
    }
}

// Can a context be created with the default format (GLES 3.1)?
bool glEsAvailable()
{
    QOpenGLContext ctx;
    if (!ctx.create())
        return false;
    return ctx.isOpenGLES() && ctx.format().version() >= qMakePair(3, 0);
}

bool pixelIs(const QImage &img, int x, int y, int r, int g, int b, int tol)
{
    if (x < 0 || y < 0 || x >= img.width() || y >= img.height())
        return false;
    const QColor c = img.pixelColor(x, y);
    return std::abs(c.red() - r) <= tol && std::abs(c.green() - g) <= tol
        && std::abs(c.blue() - b) <= tol;
}

uint32_t ctrlFrame(const std::vector<uint8_t> &ctrl)
{
    if (ctrl.size() < 5)
        return 0;
    uint32_t n = 0;
    std::memcpy(&n, ctrl.data() + 1, sizeof n);
    return n;
}

int colourLevel(uint32_t frame)
{
    // The core's formula: 40 + ((frame / 2) % 140).
    return 40 + int((frame / 2) % 140);
}

// Does the grey level on the screen match the colour of one of the last frames?
bool centreMatches(const QImage &img, const QRectF &rect, uint32_t counter)
{
    const QPoint c(int(rect.center().x()), int(rect.center().y()));
    if (!img.rect().contains(c))
        return false;
    const QColor col = img.pixelColor(c);
    for (uint32_t back = 0; back <= 12; ++back) {
        const uint32_t n = counter > back ? counter - back : 0;
        const int level = colourLevel(n);
        if (std::abs(col.red() - level) <= 8 && std::abs(col.green() - level) <= 8
            && std::abs(col.blue() - level) <= 8)
            return true;
    }
    return false;
}

} // namespace

int main(int argc, char *argv[])
{
    setupGraphics();          // BEFORE QGuiApplication
    QGuiApplication app(argc, argv);

    if (argc < 2) {
        std::fprintf(stderr, "usage: hw_test <hw_core.so> [cpu_core.so]\n");
        return 1;
    }
    const QString hwCore = QString::fromLocal8Bit(argv[1]);
    const QString swCore = argc >= 3 ? QString::fromLocal8Bit(argv[2]) : QString();

    if (!glEsAvailable()) {
        std::fprintf(stderr, "hw_test: no OpenGL ES 3 context, skipping\n");
        return 77;
    }

    QQuickWindow window;
    window.setColor(Qt::black);
    window.resize(640, 480);
    window.show();

    QElapsedTimer init;
    init.start();
    while (!window.isSceneGraphInitialized() && init.elapsed() < 4000)
        pump(10);

    if (!window.isSceneGraphInitialized()) {
        std::fprintf(stderr, "hw_test: the scene graph did not start, skipping\n");
        return 77;
    }
    auto *ri = window.rendererInterface();
    if (!ri || ri->graphicsApi() != QSGRendererInterface::OpenGL) {
        std::fprintf(stderr, "hw_test: the scene graph is not OpenGL, skipping\n");
        return 77;
    }

    // A request for desktop GL must be refused, one for GLES3 accepted.
    {
        konsolos::HwRender probe;
        check(probe.prepare(&window), "could not prepare the shared context");
        retro_hw_render_callback cb;
        std::memset(&cb, 0, sizeof cb);
        cb.context_type = RETRO_HW_CONTEXT_OPENGL_CORE;
        cb.version_major = 3;
        cb.version_minor = 3;
        check(!probe.request(&cb), "OPENGL_CORE 3.3 kabul edildi");
        cb.context_type = RETRO_HW_CONTEXT_OPENGLES3;
        check(probe.request(&cb), "OPENGLES3 reddedildi");
        probe.destroyTargets();
    }

    auto *view = new RetroView(window.contentItem());
    view->setWidth(window.width());
    view->setHeight(window.height());

    const QSize frameSize(320, 240);
    const double aspect = 4.0 / 3.0;

    bool firstGpuSession = true;
    for (int i = 0; i < 3; ++i) {
        Session session;
        session.setRenderWindow(&window);
        QString error;
        const bool started = session.start(hwCore, QString(), &error);
        check(started, "the GPU session did not start");
        if (!started) {
            std::fprintf(stderr, "hw_test: %s\n", qPrintable(error));
            return 1;
        }
        view->setSession(&session);
        pump(400);   // warm-up

        const int before = view->framesShown();
        QElapsedTimer one;
        one.start();
        while (one.elapsed() < 1000)
            pump(20);
        const int grown = view->framesShown() - before;
        check(grown >= 40, "fewer than 40 frames shown in 1 second");

        const QImage grab = window.grabWindow();
        check(!grab.isNull(), "could not grab the window");

        const QRectF rect = RetroView::targetRect(QSizeF(view->width(), view->height()),
                                                  frameSize, aspect, view->scaleMode());
        check(!rect.isEmpty(), "the target rectangle is empty");

        const std::vector<uint8_t> ctrl =
            session.host().memoryData(RETRO_MEMORY_SYSTEM_RAM);
        check(!ctrl.empty(), "could not read the core's system memory");
        const uint32_t counter = ctrlFrame(ctrl);
        if (!ctrl.empty())
            check(ctrl[0] == 0, "the core reported a GL error");

        if (!grab.isNull() && !rect.isEmpty()) {
            check(centreMatches(grab, rect, counter), "the centre colour does not match the core's frame");
            const int left = int(rect.left()) + 8;
            const int top = int(rect.top()) + 8;
            const int bottom = int(rect.bottom()) - 8;
            check(pixelIs(grab, left, top, 255, 255, 255, 40), "the mark is not at the top left of the picture");
            check(!pixelIs(grab, left, bottom, 255, 255, 255, 40), "the mark is at the bottom left of the picture");
        }

        if (firstGpuSession) {
            firstGpuSession = false;
            // Orientation of grabFrame: the mark must be at the top left of the picture.
            session.pause();
            konsolos::VideoFrame frame;
            bool got = false;
            const bool ran = session.runOnEmuThread([&] {
                got = session.host().grabFrame(frame);
            });
            check(ran && got && frame.width == unsigned(frameSize.width())
                      && frame.height == unsigned(frameSize.height()),
                  "grabFrame returned no frame");
            if (got && frame.width > 0 && frame.height > 0
                && frame.pixels.size() >= size_t(frame.width) * frame.height) {
                const QImage shot(reinterpret_cast<const uchar *>(frame.pixels.data()),
                                  int(frame.width), int(frame.height),
                                  int(frame.width) * 4, QImage::Format_RGB32);
                check(pixelIs(shot, 4, 4, 255, 255, 255, 40),
                      "grabFrame: the mark is not at the top left");
                check(!pixelIs(shot, 4, int(frame.height) - 5, 255, 255, 255, 40),
                      "grabFrame: the mark is at the bottom left");
            }
        }

        view->setSession(nullptr);
    }

    // After the GPU core, a CPU core must show its own picture.
    if (!swCore.isEmpty()) {
        Session session;
        session.setRenderWindow(&window);
        QString error;
        const bool started = session.start(swCore, QString(), &error);
        check(started, "the CPU core did not run after the GPU core");
        if (started) {
            view->setSession(&session);
            pump(300);
            const int before = view->framesShown();
            pump(1000);
            check(view->framesShown() - before >= 20, "the CPU core showed no frames");
            const QImage grab = window.grabWindow();
            check(!grab.isNull(), "could not grab the CPU core's frame");
            view->setSession(nullptr);
        }
    }

    // A failed load must return false and leave no thread behind.
    {
        Session bad;
        bad.setRenderWindow(&window);
        QString error;
        check(!bad.start(QStringLiteral("/nonexistent/konsolos_missing_libretro.so"),
                         QString(), &error),
              "loading a bad core succeeded");
        check(!error.isEmpty(), "the error text is empty");
        bool ran = false;
        check(bad.runOnEmuThread([&] { ran = true; }) && ran,
              "a thread was left after a failed load");
    }

    if (g_failures == 0)
        std::fprintf(stderr, "hw_test: ok\n");
    return g_failures == 0 ? 0 : 1;
}
