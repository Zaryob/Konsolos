// GPU çekirdeği uçtan uca testi. OpenGL ES 3 bağlamı yoksa 77 ile atlanır.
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
        std::fprintf(stderr, "hw_test: BAŞARISIZ: %s\n", what);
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

// Bağlam varsayılan biçimle (GLES 3.1) kurulabiliyor mu?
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
    // Çekirdeğin formülü: 40 + ((kare / 2) % 140).
    return 40 + int((frame / 2) % 140);
}

// Ekrandaki gri seviye, son karelerden birinin rengiyle uyuşuyor mu?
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
    setupGraphics();          // QGuiApplication'dan ÖNCE
    QGuiApplication app(argc, argv);

    if (argc < 2) {
        std::fprintf(stderr, "kullanım: hw_test <hw_çekirdek.so> [yazılım_çekirdek.so]\n");
        return 1;
    }
    const QString hwCore = QString::fromLocal8Bit(argv[1]);
    const QString swCore = argc >= 3 ? QString::fromLocal8Bit(argv[2]) : QString();

    if (!glEsAvailable()) {
        std::fprintf(stderr, "hw_test: OpenGL ES 3 bağlamı yok, atlanıyor\n");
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
        std::fprintf(stderr, "hw_test: sahne grafiği başlamadı, atlanıyor\n");
        return 77;
    }
    auto *ri = window.rendererInterface();
    if (!ri || ri->graphicsApi() != QSGRendererInterface::OpenGL) {
        std::fprintf(stderr, "hw_test: sahne grafiği OpenGL değil, atlanıyor\n");
        return 77;
    }

    // Masaüstü GL isteği reddedilmeli; GLES3 isteği kabul edilmeli.
    {
        konsolos::HwRender probe;
        check(probe.prepare(&window), "paylaşılan bağlam hazırlanamadı");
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
        check(started, "GPU oturumu başlamadı");
        if (!started) {
            std::fprintf(stderr, "hw_test: %s\n", qPrintable(error));
            return 1;
        }
        view->setSession(&session);
        pump(400);   // ısınma

        const int before = view->framesShown();
        QElapsedTimer one;
        one.start();
        while (one.elapsed() < 1000)
            pump(20);
        const int grown = view->framesShown() - before;
        check(grown >= 40, "1 saniyede en az 40 kare gösterilmedi");

        const QImage grab = window.grabWindow();
        check(!grab.isNull(), "pencere yakalanamadı");

        const QRectF rect = RetroView::targetRect(QSizeF(view->width(), view->height()),
                                                  frameSize, aspect, view->scaleMode());
        check(!rect.isEmpty(), "hedef dikdörtgen boş");

        const std::vector<uint8_t> ctrl =
            session.host().memoryData(RETRO_MEMORY_SYSTEM_RAM);
        check(!ctrl.empty(), "çekirdek sistem belleği okunamadı");
        const uint32_t counter = ctrlFrame(ctrl);
        if (!ctrl.empty())
            check(ctrl[0] == 0, "çekirdek GL hatası bildirdi");

        if (!grab.isNull() && !rect.isEmpty()) {
            check(centreMatches(grab, rect, counter), "merkez rengi çekirdeğin karesiyle uyuşmuyor");
            const int left = int(rect.left()) + 8;
            const int top = int(rect.top()) + 8;
            const int bottom = int(rect.bottom()) - 8;
            check(pixelIs(grab, left, top, 255, 255, 255, 40), "işaret resmin sol üstünde değil");
            check(!pixelIs(grab, left, bottom, 255, 255, 255, 40), "işaret resmin sol altında");
        }

        if (firstGpuSession) {
            firstGpuSession = false;
            // grabFrame yönü: işaret görüntünün sol üstünde olmalı.
            session.pause();
            konsolos::VideoFrame frame;
            bool got = false;
            const bool ran = session.runOnEmuThread([&] {
                got = session.host().grabFrame(frame);
            });
            check(ran && got && frame.width == unsigned(frameSize.width())
                      && frame.height == unsigned(frameSize.height()),
                  "grabFrame kare vermedi");
            if (got && frame.width > 0 && frame.height > 0
                && frame.pixels.size() >= size_t(frame.width) * frame.height) {
                const QImage shot(reinterpret_cast<const uchar *>(frame.pixels.data()),
                                  int(frame.width), int(frame.height),
                                  int(frame.width) * 4, QImage::Format_RGB32);
                check(pixelIs(shot, 4, 4, 255, 255, 255, 40),
                      "grabFrame: işaret görüntünün sol üstünde değil");
                check(!pixelIs(shot, 4, int(frame.height) - 5, 255, 255, 255, 40),
                      "grabFrame: işaret görüntünün sol altında");
            }
        }

        view->setSession(nullptr);
    }

    // GPU'dan sonra yazılım çekirdeği kendi görüntüsünü göstermeli.
    if (!swCore.isEmpty()) {
        Session session;
        session.setRenderWindow(&window);
        QString error;
        const bool started = session.start(swCore, QString(), &error);
        check(started, "yazılım çekirdeği GPU'dan sonra çalışmadı");
        if (started) {
            view->setSession(&session);
            pump(300);
            const int before = view->framesShown();
            pump(1000);
            check(view->framesShown() - before >= 20, "yazılım çekirdeği kare göstermedi");
            const QImage grab = window.grabWindow();
            check(!grab.isNull(), "yazılım karesi yakalanamadı");
            view->setSession(nullptr);
        }
    }

    // Hatalı yükleme false dönmeli ve iş parçacığı bırakmamalı.
    {
        Session bad;
        bad.setRenderWindow(&window);
        QString error;
        check(!bad.start(QStringLiteral("/nonexistent/konsolos_missing_libretro.so"),
                         QString(), &error),
              "hatalı çekirdek yüklemesi başarılı oldu");
        check(!error.isEmpty(), "hata metni boş");
        bool ran = false;
        check(bad.runOnEmuThread([&] { ran = true; }) && ran,
              "hatalı yüklemeden sonra iş parçacığı kaldı");
    }

    if (g_failures == 0)
        std::fprintf(stderr, "hw_test: tamam\n");
    return g_failures == 0 ? 0 : 1;
}
