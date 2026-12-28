// Draws the game's frame in the Qt Quick scene. Emulated frames come from a small
// queue, and two of them can be blended per screen refresh. For GPU cores the texture
// is wrapped directly.
#pragma once

#include <QImage>
#include <QList>
#include <QQuickItem>
#include <QRectF>
#include <QSize>
#include <QString>
#include <atomic>
#include <memory>
#include <mutex>

#include "core_host.h"
#include "frame_pacer.h"
#include "hw_render.h"

class QQuickWindow;
class QOpenGLContext;
class QSGOpacityNode;
class QSGTexture;
class Session;

class RetroView : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Session *session READ session WRITE setSession NOTIFY sessionChanged)
    Q_PROPERTY(ScaleMode scaleMode READ scaleMode WRITE setScaleMode NOTIFY scaleModeChanged)
    Q_PROPERTY(QString smoothing READ smoothing WRITE setSmoothing NOTIFY smoothingChanged)
    // "none" or "crt"; the filter itself is drawn in QML, over this item
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    // Where the picture is in the item, and its size as the core draws it
    Q_PROPERTY(QRectF picture READ picture NOTIFY pictureChanged)
    Q_PROPERTY(QSize frameSize READ frameSize NOTIFY pictureChanged)
public:
    enum ScaleMode { Integer, Aspect, Stretch };
    Q_ENUM(ScaleMode)

    explicit RetroView(QQuickItem *parent = nullptr);
    ~RetroView() override;

    Session *session() const { return m_session; }
    void setSession(Session *s);
    ScaleMode scaleMode() const { return m_mode; }
    void setScaleMode(ScaleMode m);
    QString smoothing() const { return m_smoothing; }
    void setSmoothing(const QString &value);
    QString filter() const { return m_filter; }
    void setFilter(const QString &value);
    QRectF picture() const { return m_picture; }
    QSize frameSize() const { return m_frameSize; }

    // The last frame, for the thumbnails in the in-game menu and for screenshots
    Q_INVOKABLE QImage lastFrame() const;

    // For tests: the number of different frames shown on the screen
    int framesShown() const { return m_framesShown.load(std::memory_order_relaxed); }

    // Pure geometry: static so that it can be tested
    static QRectF targetRect(QSizeF view, QSize frame, double aspect, ScaleMode mode);

signals:
    void sessionChanged();
    void scaleModeChanged();
    void smoothingChanged();
    void filterChanged();
    void pictureChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    void releaseResources() override;
    void componentComplete() override;

private:
    struct CachedTexture {
        quint32 epoch = 0;
        quint64 serial = 0;
        QSize size;
        bool flip = false;
        bool gpu = false;
        int slot = -1;
        uint32_t generation = 0;
        QSGTexture *texture = nullptr;
    };

    struct GpuSlot {
        CachedTexture tex;
        quint32 texId = 0;
        bool valid = false;
    };

    // The GPU frame held by the view: HwRender is shared for as long as needed.
    struct HeldFrame {
        konsolos::GpuFrame frame;
        std::shared_ptr<konsolos::HwRender> hw;
    };

    static constexpr int kSlots = konsolos::HwRender::kSlots;
    static constexpr int kMaxHeld = 4;
    static constexpr int kCacheSize = 4;
    static constexpr int kRecentShown = 4;
    static constexpr quint64 kNoSerial = ~quint64(0);

    void attachWindow(QQuickWindow *window);
    void onVsync();
    QSGTexture *ensureTexture(const konsolos::VideoFrame &frame);
    const CachedTexture *findTexture(quint64 serial) const;
    void trimCache();
    static void hide(QSGOpacityNode *wrap);
    void place(QSGOpacityNode *wrap, const CachedTexture *entry, qreal opacity, double aspect);
    void countShown(quint64 serial);
    void clearTextures();
    void disposeTextures();
    void applyMode();
    static QString settingsPath();

    void updateGpuSlot(const konsolos::GpuFrame &frame);
    void consumeFence(void *fence, const std::shared_ptr<konsolos::HwRender> &hw);
    void releaseHeld(const HeldFrame &held);
    void releaseAllHeld();
    void pruneGpu();
    void flushRetired(QSGOpacityNode *base, QSGOpacityNode *over);
    void dropGraphics();
    QOpenGLContext *renderContext() const;

    Session *m_session = nullptr;
    ScaleMode m_mode = Integer;
    QString m_smoothing = QStringLiteral("smooth");
    QString m_filter = QStringLiteral("none");
    QRectF m_picture;
    QSize m_frameSize;
    konsolos::FramePacer m_pacer;
    QList<CachedTexture> m_textures;
    QList<QSGTexture *> m_retired;
    GpuSlot m_gpu[kSlots];
    std::shared_ptr<konsolos::HwRender> m_hw;
    std::mutex m_heldLock;
    QList<HeldFrame> m_held;
    quint64 m_shown[2] = {kNoSerial, kNoSerial};
    quint64 m_recentShown[kRecentShown] = {kNoSerial, kNoSerial, kNoSerial, kNoSerial};
    int m_recentNext = 0;
    std::atomic<int> m_framesShown{0};
    std::atomic<quint32> m_epoch{0};
    std::atomic<bool> m_resetTextures{false};
    konsolos::VideoFrame m_lastFrame;
    QQuickWindow *m_window = nullptr;
    QMetaObject::Connection m_vsync;
    QMetaObject::Connection m_invalidated;
    double m_lastFrameRate = 0.0;
};
