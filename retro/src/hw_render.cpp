#include "hw_render.h"

#include <QCoreApplication>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QOffscreenSurface>
#include <QPair>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QThread>

#include <algorithm>

#ifndef GL_TIMEOUT_IGNORED
#define GL_TIMEOUT_IGNORED 0xFFFFFFFFFFFFFFFFull
#endif
#ifndef GL_TEXTURE_SWIZZLE_A
#define GL_TEXTURE_SWIZZLE_A 0x8E65
#endif
#ifndef GL_PACK_ROW_LENGTH
#define GL_PACK_ROW_LENGTH 0x0D02
#endif
#ifndef GL_PACK_SKIP_ROWS
#define GL_PACK_SKIP_ROWS 0x0D03
#endif
#ifndef GL_PACK_SKIP_PIXELS
#define GL_PACK_SKIP_PIXELS 0x0D04
#endif

namespace konsolos {

HwRender::HwRender() = default;

HwRender::~HwRender()
{
    teardown();
}

bool HwRender::prepare(QQuickWindow *window)
{
    if (m_prepared)
        return true;
    if (!window)
        return false;
    auto *ri = window->rendererInterface();
    if (!ri || ri->graphicsApi() != QSGRendererInterface::OpenGL)
        return false;
    auto *share = static_cast<QOpenGLContext *>(
        ri->getResource(window, QSGRendererInterface::OpenGLContextResource));
    if (!share)
        return false;

    m_ctx = std::make_unique<QOpenGLContext>();
    m_ctx->setFormat(share->format());
    m_ctx->setShareContext(share);
    if (!m_ctx->create()) {
        m_ctx.reset();
        return false;
    }
    // The cores expect GLES 3; a desktop GL context is of no use.
    if (!m_ctx->isOpenGLES() || m_ctx->format().version() < qMakePair(3, 0)) {
        m_ctx.reset();
        return false;
    }
    m_surface = std::make_unique<QOffscreenSurface>();
    m_surface->setFormat(m_ctx->format());
    m_surface->create();
    if (!m_surface->isValid()) {
        m_surface.reset();
        m_ctx.reset();
        return false;
    }
    m_prepared = true;
    return true;
}

void HwRender::teardown()
{
    if (m_active)
        return;   // the core is still using it
    if (m_ctxCurrent && m_ctx) {
        m_ctx->doneCurrent();
        m_ctxCurrent = false;
    }
    m_surface.reset();
    m_ctx.reset();
    m_gl = nullptr;
    m_prepared = false;
}

void HwRender::moveToThread(QThread *thread)
{
    if (!m_ctx || !thread)
        return;
    if (m_ctx->thread() != QThread::currentThread())
        return;   // only the owner can move it
    if (m_ctxCurrent) {
        m_ctx->doneCurrent();
        m_ctxCurrent = false;
    }
    if (thread != m_ctx->thread())
        m_ctx->moveToThread(thread);
}

void HwRender::makeCurrent()
{
    if (!m_ctx || !m_surface || m_ctxCurrent)
        return;
    m_ctx->makeCurrent(m_surface.get());
    m_gl = m_ctx->extraFunctions();
    m_ctxCurrent = true;
}

void HwRender::detachThread()
{
    if (m_ctxCurrent && m_ctx) {
        m_ctx->doneCurrent();
        m_ctxCurrent = false;
    }
    if (m_ctx && QCoreApplication::instance()
        && m_ctx->thread() == QThread::currentThread())
        m_ctx->moveToThread(QCoreApplication::instance()->thread());
}

retro_proc_address_t HwRender::procAddress(const char *name)
{
    if (!m_ctx || !name)
        return nullptr;
    return reinterpret_cast<retro_proc_address_t>(m_ctx->getProcAddress(name));
}

uintptr_t HwRender::currentFramebuffer() const
{
    // Always the same target: the core may store it and use it for every frame.
    return uintptr_t(m_targets[kCore].fbo);
}

bool HwRender::request(retro_hw_render_callback *cb)
{
    if (!m_prepared || !cb || !m_ctx)
        return false;
    if (!m_ctx->isOpenGLES())
        return false;

    int major = 0;
    int minor = 0;
    switch (cb->context_type) {
    case RETRO_HW_CONTEXT_OPENGLES2:
        major = 2;
        minor = 0;
        break;
    case RETRO_HW_CONTEXT_OPENGLES3:
        major = 3;
        minor = 0;
        break;
    case RETRO_HW_CONTEXT_OPENGLES_VERSION:
        major = int(cb->version_major);
        minor = int(cb->version_minor);
        break;
    default:
        return false;
    }
    // The requested version cannot exceed what the context really provides.
    const QPair<int, int> have = m_ctx->format().version();
    if (major > have.first || (major == have.first && minor > have.second))
        return false;

    m_cb = *cb;
    m_bottomLeftOrigin = cb->bottom_left_origin;
    m_needDepth = cb->depth || cb->stencil;
    m_active = true;
    return true;
}

bool HwRender::createTarget(int i, unsigned w, unsigned h, bool depth)
{
    auto *g = gl();
    if (!g || i < 0 || i > kCore)
        return false;
    Target &t = m_targets[i];

    g->glGenTextures(1, &t.tex);
    g->glBindTexture(GL_TEXTURE_2D, t.tex);
    g->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(w), GLsizei(h), 0,
                    GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    g->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    g->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    g->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    g->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // Cores leave alpha at 0, while the view blends two frames by opacity.
    g->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);

    g->glGenFramebuffers(1, &t.fbo);
    g->glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    g->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
    if (depth) {
        g->glGenRenderbuffers(1, &t.depth);
        g->glBindRenderbuffer(GL_RENDERBUFFER, t.depth);
        g->glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, GLsizei(w), GLsizei(h));
        g->glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                                     GL_RENDERBUFFER, t.depth);
    }
    t.inQueue = false;
    t.viewRefs.store(0);
    t.generation.store(++m_generation);   // new generation: old releases are ignored
    return g->glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void HwRender::destroyTargetLocked(int i)
{
    if (i < 0 || i > kCore)
        return;
    auto *g = gl();
    Target &t = m_targets[i];
    if (g) {
        if (t.fbo)
            g->glDeleteFramebuffers(1, &t.fbo);
        if (t.tex)
            g->glDeleteTextures(1, &t.tex);
        if (t.depth)
            g->glDeleteRenderbuffers(1, &t.depth);
    }
    // A std::atomic member cannot be copied: reset field by field.
    t.fbo = 0;
    t.tex = 0;
    t.depth = 0;
    t.inQueue = false;
    t.viewRefs.store(0);
    t.generation.store(0);
}

bool HwRender::createTargets(unsigned maxW, unsigned maxH)
{
    if (!m_gl)
        makeCurrent();
    auto *g = gl();
    if (!g)
        return false;
    maxW = maxW ? maxW : 640;
    maxH = maxH ? maxH : 480;

    destroyTargets();

    m_maxW = maxW;
    m_maxH = maxH;

    // The state of this context belongs to the core: put back everything we touch.
    GLint prevFbo = 0, prevTex = 0, prevRbo = 0;
    g->glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    g->glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
    g->glGetIntegerv(GL_RENDERBUFFER_BINDING, &prevRbo);

    bool ok = true;
    // Depth is needed only in the target the core draws to; the ring holds colour alone.
    ok = createTarget(kCore, maxW, maxH, m_needDepth);
    for (int i = 0; i < kSlots; ++i)
        ok = createTarget(i, maxW, maxH, false) && ok;

    g->glBindFramebuffer(GL_FRAMEBUFFER, GLuint(prevFbo));
    g->glBindTexture(GL_TEXTURE_2D, GLuint(prevTex));
    g->glBindRenderbuffer(GL_RENDERBUFFER, GLuint(prevRbo));

    if (!ok) {
        destroyTargets();
        return false;
    }
    m_current = 0;
    m_lastPublished = -1;
    return true;
}

void HwRender::destroyTargets()
{
    std::lock_guard<std::mutex> lock(m_lock);
    if (m_gl) {
        for (GpuFrame &f : m_queue) {
            if (f.fence)
                m_gl->glDeleteSync(GLsync(f.fence));
        }
        for (void *f : m_deadFences)
            m_gl->glDeleteSync(GLsync(f));
    }
    m_deadFences.clear();
    m_queue.clear();
    for (int i = 0; i <= kCore; ++i)
        destroyTargetLocked(i);
    m_current = -1;
    m_lastPublished = -1;
}

void HwRender::contextReset()
{
    if (!m_active)
        return;
    if (m_cb.context_reset)
        m_cb.context_reset();
}

void HwRender::contextDestroy()
{
    if (!m_active)
        return;
    if (m_cb.context_destroy)
        m_cb.context_destroy();
}

void HwRender::deactivate()
{
    m_active = false;
}

void HwRender::deletePendingFences()
{
    std::deque<void *> dead;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        dead.swap(m_deadFences);
    }
    if (!m_gl)
        return;
    for (void *f : dead)
        m_gl->glDeleteSync(GLsync(f));
}

bool HwRender::queuedLocked(int slot) const
{
    for (const GpuFrame &f : m_queue) {
        if (f.slot == slot)
            return true;
    }
    return false;
}

void HwRender::videoRefresh(unsigned w, unsigned h)
{
    if (!m_active || !m_gl || m_current < 0)
        return;
    deletePendingFences();

    // The frame cannot be larger than the target texture.
    w = std::min(w, m_maxW);
    h = std::min(h, m_maxH);
    if (w == 0 || h == 0)
        return;
    m_frameW = w;
    m_frameH = h;

    auto *g = gl();

    // Copy the core's frame into its slot in the ring. The context's state belongs to the
    // core: the bindings we touch and the scissor test are put back.
    GLint prevRead = 0, prevDraw = 0;
    g->glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevRead);
    g->glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDraw);
    const GLboolean scissor = g->glIsEnabled(GL_SCISSOR_TEST);
    const GLboolean discard = g->glIsEnabled(GL_RASTERIZER_DISCARD);
    if (scissor)
        g->glDisable(GL_SCISSOR_TEST);
    if (discard)
        g->glDisable(GL_RASTERIZER_DISCARD);
    g->glBindFramebuffer(GL_READ_FRAMEBUFFER, m_targets[kCore].fbo);
    g->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_targets[m_current].fbo);
    g->glBlitFramebuffer(0, 0, GLint(w), GLint(h), 0, 0, GLint(w), GLint(h),
                         GL_COLOR_BUFFER_BIT, GL_NEAREST);
    g->glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(prevRead));
    g->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(prevDraw));
    if (scissor)
        g->glEnable(GL_SCISSOR_TEST);
    if (discard)
        g->glEnable(GL_RASTERIZER_DISCARD);

    // The fence first, then the flush: no other context should wait for a fence that was not sent.
    GLsync sync = g->glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    g->glFlush();

    GpuFrame f;
    f.slot = m_current;
    f.texture = m_targets[m_current].tex;
    f.generation = m_targets[m_current].generation.load();
    f.width = w;
    f.height = h;
    f.maxWidth = m_maxW;
    f.maxHeight = m_maxH;
    f.bottomLeftOrigin = m_bottomLeftOrigin;
    f.time = std::chrono::steady_clock::now();

    std::lock_guard<std::mutex> lock(m_lock);
    f.serial = ++m_serial;
    f.fence = sync;
    m_targets[m_current].inQueue = true;
    m_queue.push_back(f);

    const int next = pickFreeSlotLocked();
    if (next < 0) {
        // No free slot: drop the frame being published and keep drawing to the same slot.
        m_queue.pop_back();
        m_targets[f.slot].inQueue = queuedLocked(f.slot);
        g->glDeleteSync(sync);
        return;
    }
    m_lastPublished = m_current;
    m_current = next;
}

int HwRender::pickFreeSlotLocked()
{
    for (int i = 0; i < kSlots; ++i) {
        if (!m_targets[i].inQueue && m_targets[i].viewRefs.load() == 0)
            return i;
    }
    // No free slot: take back the oldest queued slot that the view does not hold.
    for (auto it = m_queue.begin(); it != m_queue.end(); ++it) {
        const int slot = it->slot;
        if (m_targets[slot].viewRefs.load() != 0)
            continue;
        void *fence = it->fence;
        m_queue.erase(it);
        m_targets[slot].inQueue = queuedLocked(slot);
        if (fence && m_gl)
            m_gl->glDeleteSync(GLsync(fence));
        return slot;
    }
    return -1;
}

std::vector<GpuFrame> HwRender::takeFrames()
{
    std::lock_guard<std::mutex> lock(m_lock);
    std::vector<GpuFrame> out;
    out.reserve(m_queue.size());
    while (!m_queue.empty()) {
        GpuFrame f = m_queue.front();
        m_queue.pop_front();
        m_targets[f.slot].inQueue = queuedLocked(f.slot);
        // If the target was created again, the frame is stale.
        if (f.generation != m_targets[f.slot].generation.load()) {
            // We are on the render thread: the emulation thread deletes the fence.
            if (f.fence)
                m_deadFences.push_back(f.fence);
            continue;
        }
        m_targets[f.slot].viewRefs.fetch_add(1);
        out.push_back(f);
    }
    return out;
}

void HwRender::addViewRef(int slot, uint32_t generation)
{
    if (slot < 0 || slot >= kSlots)
        return;
    if (m_targets[slot].generation.load() != generation)
        return;
    m_targets[slot].viewRefs.fetch_add(1);
}

void HwRender::releaseViewRef(int slot, uint32_t generation)
{
    if (slot < 0 || slot >= kSlots)
        return;
    if (m_targets[slot].generation.load() != generation)
        return;   // old generation: ignore
    int prev = m_targets[slot].viewRefs.fetch_sub(1);
    if (prev <= 0)
        m_targets[slot].viewRefs.store(0);
}

void HwRender::releaseFence(void *fence)
{
    if (!fence)
        return;
    std::lock_guard<std::mutex> lock(m_lock);
    m_deadFences.push_back(fence);
}

bool HwRender::readFrame(unsigned &w, unsigned &h, std::vector<uint32_t> &pixels)
{
    if (!m_active || !m_gl || m_lastPublished < 0)
        return false;
    const int slot = m_lastPublished;
    const Target &t = m_targets[slot];
    w = m_frameW;
    h = m_frameH;
    if (w == 0 || h == 0 || t.fbo == 0)
        return false;

    auto *g = gl();
    // The state of this context belongs to the core: restore it around the read-back.
    GLint prevFbo = 0, prevPack = 0, prevAlign = 4;
    GLint prevRowLength = 0, prevSkipPixels = 0, prevSkipRows = 0;
    g->glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    g->glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &prevPack);
    g->glGetIntegerv(GL_PACK_ALIGNMENT, &prevAlign);
    g->glGetIntegerv(GL_PACK_ROW_LENGTH, &prevRowLength);
    g->glGetIntegerv(GL_PACK_SKIP_PIXELS, &prevSkipPixels);
    g->glGetIntegerv(GL_PACK_SKIP_ROWS, &prevSkipRows);

    g->glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    g->glPixelStorei(GL_PACK_ALIGNMENT, 1);
    g->glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    g->glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    g->glPixelStorei(GL_PACK_SKIP_ROWS, 0);

    g->glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    std::vector<uint8_t> buf(size_t(w) * h * 4);
    g->glReadPixels(0, 0, GLsizei(w), GLsizei(h), GL_RGBA, GL_UNSIGNED_BYTE, buf.data());

    g->glBindFramebuffer(GL_FRAMEBUFFER, GLuint(prevFbo));
    g->glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(prevPack));
    g->glPixelStorei(GL_PACK_ALIGNMENT, prevAlign);
    g->glPixelStorei(GL_PACK_ROW_LENGTH, prevRowLength);
    g->glPixelStorei(GL_PACK_SKIP_PIXELS, prevSkipPixels);
    g->glPixelStorei(GL_PACK_SKIP_ROWS, prevSkipRows);

    pixels.resize(size_t(w) * h);
    for (unsigned y = 0; y < h; ++y) {
        const unsigned srcRow = m_bottomLeftOrigin ? (h - 1 - y) : y;
        const uint8_t *s = buf.data() + size_t(srcRow) * w * 4;
        uint32_t *d = pixels.data() + size_t(y) * w;
        for (unsigned x = 0; x < w; ++x) {
            d[x] = 0xff000000u | (uint32_t(s[x * 4]) << 16)
                 | (uint32_t(s[x * 4 + 1]) << 8) | uint32_t(s[x * 4 + 2]);
        }
    }
    return true;
}

} // namespace konsolos
