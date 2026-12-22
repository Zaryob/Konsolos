// konsolos-retro: OpenGL context and frame ring for libretro GPU cores.
// Qt Gui/OpenGL; GL calls go through QOpenGLExtraFunctions.
#pragma once

#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QSize>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

#include "core_host.h"
#include "libretro.h"

class QOpenGLExtraFunctions;
class QQuickWindow;
class QThread;

namespace konsolos {

class HwRender : public HwRenderHost {
public:
    // Number of targets: the view holds at most 4 frames and one is being drawn, so a slot
    // is always free or can be taken back.
    static constexpr int kSlots = 6;
    // The single target the core draws to. Most cores ask for the FBO once and store it
    // (RetroArch always returns the same one); the frame is then copied to a slot in the ring.
    static constexpr int kCore = kSlots;

    HwRender();
    ~HwRender() override;

    // GUI thread: a context shared with the scene graph, and a surface.
    bool prepare(QQuickWindow *window);
    void teardown();

    // Moves the context to the emulation thread (called by its owner).
    void moveToThread(QThread *thread);

    // HwRenderHost
    bool prepared() const override { return m_prepared; }
    bool request(retro_hw_render_callback *cb) override;
    uintptr_t currentFramebuffer() const override;
    retro_proc_address_t procAddress(const char *name) override;
    bool active() const override { return m_active; }
    void videoRefresh(unsigned w, unsigned h) override;
    bool createTargets(unsigned maxW, unsigned maxH) override;
    void destroyTargets() override;
    void contextReset() override;
    void contextDestroy() override;
    void deactivate() override;
    std::vector<GpuFrame> takeFrames() override;
    void addViewRef(int slot, uint32_t generation) override;
    void releaseViewRef(int slot, uint32_t generation) override;
    void releaseFence(void *fence) override;
    bool readFrame(unsigned &w, unsigned &h, std::vector<uint32_t> &pixels) override;
    void makeCurrent() override;
    void detachThread() override;

private:
    struct Target {
        unsigned fbo = 0;
        unsigned tex = 0;
        unsigned depth = 0;
        bool inQueue = false;
        std::atomic<int> viewRefs{0};
        std::atomic<uint32_t> generation{0};
    };

    bool createTarget(int i, unsigned w, unsigned h, bool depth);
    void destroyTargetLocked(int i);
    int pickFreeSlotLocked();      // called with m_lock held
    bool queuedLocked(int slot) const;
    void deletePendingFences();
    QOpenGLExtraFunctions *gl() const { return m_gl; }

    std::unique_ptr<QOpenGLContext> m_ctx;
    std::unique_ptr<QOffscreenSurface> m_surface;
    QOpenGLExtraFunctions *m_gl = nullptr;
    bool m_prepared = false;
    bool m_active = false;
    bool m_ctxCurrent = false;

    retro_hw_render_callback m_cb{};
    bool m_bottomLeftOrigin = false;
    bool m_needDepth = false;

    unsigned m_maxW = 0, m_maxH = 0;
    unsigned m_frameW = 0, m_frameH = 0;
    uint32_t m_generation = 0;

    Target m_targets[kSlots + 1];   // the ring and the core's target
    int m_current = -1;
    int m_lastPublished = -1;

    mutable std::mutex m_lock;
    std::deque<GpuFrame> m_queue;
    std::deque<void *> m_deadFences;   // fences returned by the view
    uint64_t m_serial = 0;
};

} // namespace konsolos
