#include "videoview.h"

#include <mpv/client.h>
#include <mpv/render_gl.h>

#include <QDateTime>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QPointer>
#include <QStandardPaths>
#include <QVector>

#include "mediastatus.h"

#include <algorithm>
#include <clocale>

namespace {

void *getProc(void *, const char *name)
{
    QOpenGLContext *ctx = QOpenGLContext::currentContext();
    return ctx ? reinterpret_cast<void *>(ctx->getProcAddress(QByteArray(name))) : nullptr;
}

// The render update comes from mpv's threads. It carries a QPointer that is
// cleared when the item goes away, so a late update never touches it.
struct RenderBridge {
    QPointer<VideoView> view;
};

void onRenderUpdate(void *ctx)
{
    QPointer<VideoView> view = static_cast<RenderBridge *>(ctx)->view;
    if (view)
        QMetaObject::invokeMethod(view.data(), [view] { if (view) view->update(); }, Qt::QueuedConnection);
}

class MpvRenderer : public QQuickFramebufferObject::Renderer
{
public:
    explicit MpvRenderer(VideoView *view) : m_core(view->core())
    {
        m_bridge.view = view;
    }
    ~MpvRenderer() override
    {
        // Runs on the render thread with the GL context current, as mpv needs.
        if (m_ctx)
            mpv_render_context_free(m_ctx);
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        if (!m_ctx && m_core && m_core->handle) {
            mpv_opengl_init_params gl{getProc, nullptr};
            mpv_render_param params[] = {
                {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
                {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl},
                {MPV_RENDER_PARAM_INVALID, nullptr},
            };
            const int err = mpv_render_context_create(&m_ctx, m_core->handle, params);
            if (err >= 0) {
                mpv_render_context_set_update_callback(m_ctx, onRenderUpdate, &m_bridge);
                QPointer<VideoView> view = m_bridge.view;
                QMetaObject::invokeMethod(view.data(), [view] { if (view) view->renderReady(); },
                                          Qt::QueuedConnection);
            }
            else {
                qWarning("mpv render context: %s", mpv_error_string(err));
                m_ctx = nullptr;
            }
        }
        return QQuickFramebufferObject::Renderer::createFramebufferObject(size);
    }

    void render() override
    {
        if (!m_ctx)
            return;
        QOpenGLFramebufferObject *fbo = framebufferObject();
        mpv_opengl_fbo target{int(fbo->handle()), fbo->width(), fbo->height(), 0};
        int flip = 0;   // the item mirrors vertically instead
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &target},
            {MPV_RENDER_PARAM_FLIP_Y, &flip},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        mpv_render_context_render(m_ctx, params);
    }

private:
    std::shared_ptr<MpvCore> m_core;   // keeps the core alive until m_ctx is freed
    RenderBridge m_bridge;
    mpv_render_context *m_ctx = nullptr;
};

QString langName(const QString &lang)
{
    // ISO 639-2 codes in files ("tur", "eng") shown as the usual two letters.
    static const QHash<QString, QString> three = {
        {QStringLiteral("tur"), QStringLiteral("TR")}, {QStringLiteral("eng"), QStringLiteral("EN")},
        {QStringLiteral("deu"), QStringLiteral("DE")}, {QStringLiteral("ger"), QStringLiteral("DE")},
        {QStringLiteral("fra"), QStringLiteral("FR")}, {QStringLiteral("fre"), QStringLiteral("FR")},
        {QStringLiteral("spa"), QStringLiteral("ES")}, {QStringLiteral("ita"), QStringLiteral("IT")},
        {QStringLiteral("jpn"), QStringLiteral("JA")}, {QStringLiteral("rus"), QStringLiteral("RU")},
        {QStringLiteral("ara"), QStringLiteral("AR")}, {QStringLiteral("por"), QStringLiteral("PT")},
    };
    if (lang.isEmpty())
        return {};
    const QString l = lang.toLower();
    return three.value(l, l.left(2).toUpper());
}

} // namespace

MpvCore::~MpvCore()
{
    if (handle)
        mpv_terminate_destroy(handle);
}

VideoView::VideoView(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
{
    // mpv already draws the right way up into the FBO; mirroring turned the
    // picture (and the subtitles) upside down on the device.
    setMirrorVertically(false);

    // mpv refuses to start under a locale with a decimal comma (tr_TR).
    std::setlocale(LC_NUMERIC, "C");
    m_mpv = mpv_create();
    m_core = std::make_shared<MpvCore>();
    m_core->handle = m_mpv;
    if (!m_mpv) {
        m_error = QStringLiteral("mpv");
        return;
    }
    const std::pair<const char *, const char *> options[] = {
        {"vo", "libmpv"},
        {"hwdec", "auto-copy"},     // HEVC through rpi-hevc-dec, copied back
        // The Pi's HEVC decoder hands out its own tiled layout (SAND); the
        // render API showed it garbled. Plain 4:2:0 before drawing fixes it.
        {"vf", "format=fmt=yuv420p"},
        {"keep-open", "yes"},
        {"idle", "yes"},
        {"osc", "no"},
        {"terminal", "no"},
        {"config", "no"},
        {"load-scripts", "no"},
        {"ytdl", "no"},              // never fetch anything from the network
        {"input-default-bindings", "no"},
        {"sub-auto", "fuzzy"},
        {"slang", "tur,tr,eng,en"},
        {"msg-level", "all=error"},
    };
    for (const auto &o : options)
        mpv_set_option_string(m_mpv, o.first, o.second);
    // KONSOLOS_MPV_LOG=1 prints mpv's own log on stderr while debugging.
    if (qEnvironmentVariableIntValue("KONSOLOS_MPV_LOG") > 0) {
        mpv_set_option_string(m_mpv, "terminal", "yes");
        mpv_set_option_string(m_mpv, "msg-level", "all=v");
    }
    if (mpv_initialize(m_mpv) < 0) {
        m_core.reset();
        m_mpv = nullptr;
        m_error = QStringLiteral("mpv");
        return;
    }
    mpv_observe_property(m_mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "volume", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 0, "chapter", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 0, "eof-reached", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "hwdec-current", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 0, "sid", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 0, "aid", MPV_FORMAT_STRING);

    mpv_set_wakeup_callback(m_mpv, [](void *ctx) {
        QPointer<VideoView> view(static_cast<VideoView *>(ctx));
        QMetaObject::invokeMethod(view, [view] { if (view) view->processEvents(); }, Qt::QueuedConnection);
    }, this);
}

VideoView::~VideoView()
{
    MediaStatus::instance()->setVideoPlaying(false);
    if (m_mpv) {
        mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
        const char *stop[] = {"stop", nullptr};
        mpv_command(m_mpv, stop);
    }
    // The core goes when the renderer has freed its render context too.
    m_core.reset();
}

QQuickFramebufferObject::Renderer *VideoView::createRenderer() const
{
    return new MpvRenderer(const_cast<VideoView *>(this));
}

void VideoView::command(const QStringList &args)
{
    if (!m_mpv)
        return;
    QList<QByteArray> bytes;
    for (const QString &a : args)
        bytes << a.toUtf8();
    QVector<const char *> argv;
    for (const QByteArray &b : bytes)
        argv << b.constData();
    argv << nullptr;
    mpv_command_async(m_mpv, 0, argv.data());
}

void VideoView::setSource(const QString &path)
{
    if (m_source == path)
        return;
    m_source = path;
    m_ended = false;
    m_error.clear();
    m_position = 0;
    m_duration = 0;
    emit errorChanged();
    if (path.isEmpty())
        command({QStringLiteral("stop")});
    else if (m_renderReady)
        command({QStringLiteral("loadfile"), path});
    // else: loaded from renderReady(); the item has to be drawn once first.
    update();
    emit sourceChanged();
    emit stateChanged();
    updateStatus();
}

void VideoView::renderReady()
{
    if (m_renderReady)
        return;
    m_renderReady = true;
    if (!m_source.isEmpty())
        command({QStringLiteral("loadfile"), m_source});
}

void VideoView::togglePause()
{
    command({QStringLiteral("cycle"), QStringLiteral("pause")});
}

void VideoView::seekRelative(double seconds)
{
    command({QStringLiteral("seek"), QString::number(seconds, 'f', 1), QStringLiteral("relative")});
}

void VideoView::changeVolume(int delta)
{
    command({QStringLiteral("add"), QStringLiteral("volume"), QString::number(delta)});
}

void VideoView::cycleSubtitle()
{
    command({QStringLiteral("cycle"), QStringLiteral("sub")});
}

void VideoView::cycleAudio()
{
    command({QStringLiteral("cycle"), QStringLiteral("audio")});
}

void VideoView::chapter(int delta)
{
    command({QStringLiteral("add"), QStringLiteral("chapter"), QString::number(delta)});
}

void VideoView::stop()
{
    setSource(QString());
}

void VideoView::processEvents()
{
    while (m_mpv) {
        mpv_event *ev = mpv_wait_event(m_mpv, 0);
        if (ev->event_id == MPV_EVENT_NONE)
            break;
        switch (ev->event_id) {
        case MPV_EVENT_PROPERTY_CHANGE: {
            auto *p = static_cast<mpv_event_property *>(ev->data);
            const QByteArray name(p->name);
            if (!p->data) {
                if (name == "duration") { m_duration = 0; emit stateChanged(); }
                break;
            }
            if (name == "time-pos") {
                m_position = *static_cast<double *>(p->data);
                emit positionChanged();
            } else if (name == "duration") {
                m_duration = *static_cast<double *>(p->data);
                emit stateChanged();
            } else if (name == "pause") {
                m_paused = *static_cast<int *>(p->data) != 0;
                emit stateChanged();
                updateStatus();
            } else if (name == "volume") {
                m_volume = int(*static_cast<int64_t *>(p->data));
                emit stateChanged();
            } else if (name == "chapter") {
                const int idx = int(*static_cast<int64_t *>(p->data));
                m_chapterTitle = (idx >= 0 && idx < m_chapterTitles.size()) ? m_chapterTitles.at(idx).toString() : QString();
                emit chapterChanged();
            } else if (name == "eof-reached") {
                if (*static_cast<int *>(p->data)) {
                    m_ended = true;
                    emit stateChanged();
                    updateStatus();
                    emit ended();
                }
            } else if (name == "hwdec-current") {
                const QString hw = QString::fromUtf8(*static_cast<char **>(p->data));
                m_hardware = !hw.isEmpty() && hw != QLatin1String("no");
                emit stateChanged();
            } else if (name == "sid" || name == "aid") {
                readTracks();
            }
            break;
        }
        case MPV_EVENT_FILE_LOADED: {
            char *fmt = mpv_get_property_string(m_mpv, "video-format");
            m_codec = fmt ? QString::fromUtf8(fmt).toUpper() : QString();
            if (fmt)
                mpv_free(fmt);
            int64_t w = 0, h = 0;
            mpv_get_property(m_mpv, "video-params/w", MPV_FORMAT_INT64, &w);
            mpv_get_property(m_mpv, "video-params/h", MPV_FORMAT_INT64, &h);
            m_resolution = w > 0 ? QStringLiteral("%1×%2").arg(w).arg(h) : QString();
            readChapters();
            readTracks();
            emit stateChanged();
            break;
        }
        case MPV_EVENT_VIDEO_RECONFIG: {
            int64_t w = 0, h = 0;
            mpv_get_property(m_mpv, "video-params/w", MPV_FORMAT_INT64, &w);
            mpv_get_property(m_mpv, "video-params/h", MPV_FORMAT_INT64, &h);
            m_resolution = w > 0 ? QStringLiteral("%1×%2").arg(w).arg(h) : QString();
            char *fmt = mpv_get_property_string(m_mpv, "video-format");
            if (fmt) {
                m_codec = QString::fromUtf8(fmt).toUpper();
                mpv_free(fmt);
            }
            emit stateChanged();
            break;
        }
        case MPV_EVENT_END_FILE: {
            auto *e = static_cast<mpv_event_end_file *>(ev->data);
            if (e->reason == MPV_END_FILE_REASON_ERROR) {
                m_error = QString::fromUtf8(mpv_error_string(e->error));
                emit errorChanged();
            }
            break;
        }
        default:
            break;
        }
    }
}

void VideoView::readChapters()
{
    m_chapterTimes.clear();
    m_chapterTitles.clear();
    int64_t count = 0;
    mpv_get_property(m_mpv, "chapter-list/count", MPV_FORMAT_INT64, &count);
    for (int64_t i = 0; i < count; ++i) {
        double t = 0;
        mpv_get_property(m_mpv, QStringLiteral("chapter-list/%1/time").arg(i).toUtf8().constData(),
                         MPV_FORMAT_DOUBLE, &t);
        char *title = mpv_get_property_string(m_mpv, QStringLiteral("chapter-list/%1/title").arg(i).toUtf8().constData());
        m_chapterTimes << t;
        m_chapterTitles << (title ? QString::fromUtf8(title) : QString());
        if (title)
            mpv_free(title);
    }
    emit chapterChanged();
}

void VideoView::readTracks()
{
    int64_t count = 0;
    mpv_get_property(m_mpv, "track-list/count", MPV_FORMAT_INT64, &count);
    int audioCount = 0, audioSel = 0;
    QString sub;
    for (int64_t i = 0; i < count; ++i) {
        const QByteArray base = QByteArray("track-list/") + QByteArray::number(i) + '/';
        char *type = mpv_get_property_string(m_mpv, (base + "type").constData());
        int sel = 0;
        mpv_get_property(m_mpv, (base + "selected").constData(), MPV_FORMAT_FLAG, &sel);
        const QString t = type ? QString::fromUtf8(type) : QString();
        if (type)
            mpv_free(type);
        if (t == QLatin1String("audio")) {
            ++audioCount;
            if (sel)
                audioSel = audioCount;
        } else if (t == QLatin1String("sub") && sel) {
            char *lang = mpv_get_property_string(m_mpv, (base + "lang").constData());
            sub = lang ? langName(QString::fromUtf8(lang)) : QStringLiteral("?");
            if (lang)
                mpv_free(lang);
        }
    }
    m_subLabel = sub;
    m_audioLabel = audioCount > 1 ? QStringLiteral("%1/%2").arg(audioSel).arg(audioCount) : QString();
    emit tracksChanged();
}

void VideoView::updateStatus()
{
    MediaStatus::instance()->setVideoPlaying(playing() && !m_paused);
}

