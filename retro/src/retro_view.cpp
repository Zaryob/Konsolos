#include "retro_view.h"
#include "session.h"

#include <QRunnable>
#include <QQuickWindow>
#include <QSGOpacityNode>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>
#include <QSettings>
#include <QStandardPaths>
#include <QSGTexture>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

namespace {

double steadySeconds(std::chrono::steady_clock::time_point tp)
{
    return std::chrono::duration<double>(tp.time_since_epoch()).count();
}

// Dokular çizim iş parçacığına aittir; silme işi oraya verilir.
class TextureCleanup : public QRunnable {
public:
    explicit TextureCleanup(QList<QSGTexture *> textures) : m_textures(std::move(textures)) {}
    ~TextureCleanup() override { qDeleteAll(m_textures); }

    void run() override
    {
        qDeleteAll(m_textures);
        m_textures.clear();
    }

private:
    QList<QSGTexture *> m_textures;
};

} // namespace

QString RetroView::settingsPath()
{
    const QByteArray dir = qgetenv("KONSOLOS_CONFIG_DIR");
    if (!dir.isEmpty())
        return QString::fromLocal8Bit(dir) + QStringLiteral("/konsolos.conf");
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/konsolos/konsolos.conf");
}

RetroView::RetroView(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);

    {
        QSettings settings(settingsPath(), QSettings::IniFormat);
        const QString mode = settings.value(QStringLiteral("retro/akicilik"))
                                 .toString().trimmed().toLower();
        if (mode == QLatin1String("sharp") || mode == QLatin1String("keskin"))
            m_smoothing = QStringLiteral("sharp");
        const int scale = settings.value(QStringLiteral("retro/olcek"), int(m_mode)).toInt();
        if (scale >= int(Integer) && scale <= int(Stretch))
            m_mode = ScaleMode(scale);
    }
    applyMode();

    connect(this, &QQuickItem::windowChanged, this, &RetroView::attachWindow);
}

RetroView::~RetroView()
{
    if (!m_textures.isEmpty())
        disposeTextures();
}

void RetroView::applyMode()
{
    m_pacer.setMode(m_smoothing == QLatin1String("sharp")
                        ? konsolos::FramePacer::Mode::Sharp
                        : konsolos::FramePacer::Mode::Smooth);
}

void RetroView::componentComplete()
{
    QQuickItem::componentComplete();
    attachWindow(window());
}

void RetroView::attachWindow(QQuickWindow *w)
{
    if (w == m_window)
        return;
    if (m_window && m_vsync)
        disconnect(m_vsync);
    if (m_window && m_invalidated)
        disconnect(m_invalidated);
    m_vsync = {};
    m_invalidated = {};
    m_window = w;
    if (!m_window)
        return;
    m_vsync = connect(m_window, &QQuickWindow::afterAnimating, this, &RetroView::onVsync);
    m_invalidated = connect(m_window, &QQuickWindow::sceneGraphInvalidated,
                            this, &RetroView::clearTextures, Qt::DirectConnection);
}

void RetroView::onVsync()
{
    if (!m_session || m_session->paused() || !isVisible())
        return;
    update();
}

void RetroView::setSession(Session *s)
{
    if (s == m_session)
        return;
    if (m_session)
        disconnect(m_session, nullptr, this, nullptr);
    m_session = s;
    // Dokular çizim iş parçacığında; yalnızca işaretle, orada silinir.
    m_epoch.fetch_add(1, std::memory_order_relaxed);
    m_resetTextures.store(true, std::memory_order_relaxed);
    m_framesShown.store(0, std::memory_order_relaxed);
    m_lastFrame = konsolos::VideoFrame();
    m_pacer.reset();
    m_lastFrameRate = 0.0;

    if (m_session) {
        connect(m_session, &Session::frameReady, this, &QQuickItem::update);
        connect(m_session, &Session::pausedChanged, this, [this] {
            if (m_session && m_session->paused())
                m_pacer.reset();
            update();
        });
        connect(m_session, &Session::fastForwardChanged, this, [this] {
            m_pacer.reset();
            update();
        });
        // Oturum bizden önce yok edilirse işaretçiyi bırak.
        connect(m_session, &QObject::destroyed, this, [this] {
            m_session = nullptr;
            update();
        });
    }
    emit sessionChanged();
    update();
}

void RetroView::setScaleMode(ScaleMode m)
{
    if (m == m_mode)
        return;
    m_mode = m;
    QSettings settings(settingsPath(), QSettings::IniFormat);
    settings.setValue(QStringLiteral("retro/olcek"), int(m_mode));
    settings.sync();
    emit scaleModeChanged();
    update();
}

void RetroView::setSmoothing(const QString &value)
{
    const QString mode = value.trimmed().toLower() == QLatin1String("sharp")
                             ? QStringLiteral("sharp")
                             : QStringLiteral("smooth");
    if (mode == m_smoothing)
        return;
    m_smoothing = mode;
    applyMode();
    QSettings settings(settingsPath(), QSettings::IniFormat);
    settings.setValue(QStringLiteral("retro/akicilik"), m_smoothing);
    settings.sync();
    emit smoothingChanged();
    update();
}

QImage RetroView::lastFrame() const
{
    const size_t need = size_t(m_lastFrame.width) * m_lastFrame.height;
    if (m_lastFrame.width == 0 || m_lastFrame.height == 0 || m_lastFrame.pixels.size() < need)
        return {};
    return QImage(reinterpret_cast<const uchar *>(m_lastFrame.pixels.data()),
                  int(m_lastFrame.width), int(m_lastFrame.height),
                  int(m_lastFrame.width) * 4, QImage::Format_RGB32).copy();
}

QRectF RetroView::targetRect(QSizeF view, QSize frame, double aspect, ScaleMode mode)
{
    if (frame.isEmpty() || view.isEmpty())
        return {};
    if (mode == Stretch)
        return QRectF(QPointF(0, 0), view);
    QSizeF size;
    if (mode == Integer) {
        // Kare piksel, tam sayı ölçek: 256x240 -> 512x480 (640x480 ekranda)
        int k = int(std::floor(std::min(view.width() / frame.width(), view.height() / frame.height())));
        k = std::max(k, 1);
        size = QSizeF(frame.width() * k, frame.height() * k);
    } else {
        // Çekirdeğin bildirdiği en-boy oranı (0 ise genişlik/yükseklik)
        double a = aspect > 0 ? aspect : double(frame.width()) / frame.height();
        size = QSizeF(view.width(), view.width() / a);
        if (size.height() > view.height())
            size = QSizeF(view.height() * a, view.height());
    }
    return QRectF(std::round((view.width() - size.width()) / 2),
                  std::round((view.height() - size.height()) / 2),
                  size.width(), size.height());
}

QSGTexture *RetroView::ensureTexture(const konsolos::VideoFrame &frame)
{
    if (!m_window || frame.width == 0 || frame.height == 0)
        return nullptr;
    if (frame.pixels.size() < size_t(frame.width) * frame.height)
        return nullptr;

    const quint32 epoch = m_epoch.load(std::memory_order_relaxed);
    for (const CachedTexture &c : m_textures) {
        if (c.epoch == epoch && c.serial == quint64(frame.serial))
            return c.texture;
    }

    // Kopya şart: doku yüklemesi sonraya kalabilir, kare belleği ise yakında gider.
    const QImage image = QImage(reinterpret_cast<const uchar *>(frame.pixels.data()),
                                int(frame.width), int(frame.height), int(frame.width) * 4,
                                QImage::Format_RGB32).copy();
    QSGTexture *tex = m_window->createTextureFromImage(image);
    if (!tex)
        return nullptr;
    tex->setFiltering(QSGTexture::Nearest);   // keskin piksel
    tex->setMipmapFiltering(QSGTexture::None);
    m_textures.append({epoch, quint64(frame.serial),
                       QSize(int(frame.width), int(frame.height)), tex});
    return tex;
}

const RetroView::CachedTexture *RetroView::findTexture(quint64 serial) const
{
    const quint32 epoch = m_epoch.load(std::memory_order_relaxed);
    for (const CachedTexture &c : m_textures) {
        if (c.epoch == epoch && c.serial == serial)
            return &c;
    }
    return nullptr;
}

void RetroView::trimCache()
{
    // Ekrandaki dokular silinmez: düğümler hâlâ onlara bakıyor olabilir.
    while (m_textures.size() > kCacheSize) {
        int victim = -1;
        for (int i = 0; i < m_textures.size(); ++i) {
            const quint64 serial = m_textures.at(i).serial;
            if (serial == m_shown[0] || serial == m_shown[1])
                continue;
            victim = i;
            break;
        }
        if (victim < 0)
            break;
        delete m_textures.takeAt(victim).texture;
    }
}

// Gizlenen düğüm tamamen kaldırılır: saydamlığı sıfır olsa bile çizici
// dokusuna bakabilir, doku ise önbellekten silinmiş olabilir.
void RetroView::hide(QSGOpacityNode *wrap)
{
    if (QSGNode *node = wrap->firstChild()) {
        wrap->removeChildNode(node);
        delete node;
    }
    wrap->setOpacity(0.0);
}

void RetroView::place(QSGOpacityNode *wrap, const CachedTexture *entry, qreal opacity,
                      double aspect)
{
    if (!entry || !entry->texture) {
        hide(wrap);
        return;
    }
    auto *node = static_cast<QSGSimpleTextureNode *>(wrap->firstChild());
    if (!node) {
        node = new QSGSimpleTextureNode;
        node->setOwnsTexture(false);
        node->setFiltering(QSGTexture::Nearest);
        // Dokusu olmayan düğüm sahneye eklenmez: yazılım çizici çöker.
        node->setTexture(entry->texture);
        node->setRect(targetRect(size(), entry->size, aspect, m_mode));
        wrap->appendChildNode(node);
        wrap->setOpacity(opacity);
        return;
    }
    node->setTexture(entry->texture);
    node->setRect(targetRect(size(), entry->size, aspect, m_mode));
    wrap->setOpacity(opacity);
}

void RetroView::countShown(quint64 serial)
{
    for (int i = 0; i < kRecentShown; ++i) {
        if (m_recentShown[i] == serial)
            return;
    }
    m_recentShown[m_recentNext] = serial;
    m_recentNext = (m_recentNext + 1) % kRecentShown;
    m_framesShown.fetch_add(1, std::memory_order_relaxed);
}

void RetroView::clearTextures()
{
    for (const CachedTexture &c : m_textures)
        delete c.texture;
    m_textures.clear();
    m_shown[0] = kNoSerial;
    m_shown[1] = kNoSerial;
}

void RetroView::disposeTextures()
{
    QList<QSGTexture *> textures;
    textures.reserve(m_textures.size());
    for (const CachedTexture &c : m_textures)
        textures.append(c.texture);
    m_textures.clear();
    m_shown[0] = kNoSerial;
    m_shown[1] = kNoSerial;
    if (textures.isEmpty())
        return;

    auto *job = new TextureCleanup(std::move(textures));
    if (m_window)
        m_window->scheduleRenderJob(job, QQuickWindow::NoStage);   // iş sahipliği pencerede
    else
        delete job;   // pencere yok: dokuları da siler
}

void RetroView::releaseResources()
{
    // Öğe sahnede kalabilir (pencere kaynak boşaltıyor olabilir): düğümler
    // silinen dokulara bakmasın diye bir sonraki eşlemede kaldırılır.
    m_resetTextures.store(true, std::memory_order_relaxed);
    disposeTextures();
    update();
    m_lastFrame = konsolos::VideoFrame();
    m_pacer.reset();
}

QSGNode *RetroView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    // Kök: siyah zemin ile taban ve üst kare için saydamlık düğümleri.
    auto *root = static_cast<QSGNode *>(old);
    if (!root) {
        root = new QSGNode;
        root->appendChildNode(new QSGSimpleRectNode(boundingRect(), Qt::black));
        auto *base = new QSGOpacityNode;
        base->setOpacity(0.0);
        root->appendChildNode(base);
        auto *over = new QSGOpacityNode;
        over->setOpacity(0.0);
        root->appendChildNode(over);
    }

    auto *bg = static_cast<QSGSimpleRectNode *>(root->childAtIndex(0));
    auto *baseWrap = static_cast<QSGOpacityNode *>(root->childAtIndex(1));
    auto *overWrap = static_cast<QSGOpacityNode *>(root->childAtIndex(2));
    bg->setRect(boundingRect());

    if (m_resetTextures.exchange(false, std::memory_order_relaxed)) {
        hide(baseWrap);
        hide(overWrap);
        clearTextures();   // önceki oturumun dokuları burada atılır
    }

    if (!m_session) {
        hide(baseWrap);
        hide(overWrap);
        return root;
    }

    const double fps = m_session->host().avInfo().timing.fps;
    if (fps > 0.0 && fps != m_lastFrameRate) {
        m_lastFrameRate = fps;
        m_pacer.setFrameRate(fps);
    }

    // Gelen her kare önbelleğe yüklenir: gösterim bir tazeleme geriden gelir,
    // seçilen kare çoğu zaman bu turda taze gelmez.
    std::vector<konsolos::VideoFrame> fresh = m_session->host().video().takeFrames();
    for (const konsolos::VideoFrame &f : fresh) {
        m_pacer.frame(int64_t(f.serial), steadySeconds(f.time));
        if (f.width == 0 || f.height == 0
            || f.pixels.size() < size_t(f.width) * f.height)
            continue;
        ensureTexture(f);
        m_lastFrame = f;
    }
    const konsolos::Mix mix = m_pacer.refresh(steadySeconds(std::chrono::steady_clock::now()));

    const CachedTexture *older = mix.older >= 0 ? findTexture(quint64(mix.older)) : nullptr;
    const CachedTexture *newer = (mix.newer >= 0 && mix.newer != mix.older)
                                     ? findTexture(quint64(mix.newer))
                                     : nullptr;
    if (!older && !newer) {
        // Elde doku yok (duraklama, gizli pencere): son görüntü korunur.
        return root;
    }

    const double aspect = m_session->host().avInfo().geometry.aspect_ratio;

    if (older && newer) {
        place(baseWrap, older, 1.0, aspect);
        place(overWrap, newer, qreal(std::clamp(mix.weight, 0.0f, 1.0f)), aspect);
        m_shown[0] = older->serial;
        m_shown[1] = newer->serial;
        countShown(older->serial);
        countShown(newer->serial);
    } else {
        const CachedTexture *only = older ? older : newer;
        place(baseWrap, only, 1.0, aspect);
        hide(overWrap);
        m_shown[0] = only->serial;
        m_shown[1] = kNoSerial;
        countShown(only->serial);
    }
    trimCache();   // seçilenler belli olduktan sonra: gereken kare silinmesin
    return root;
}
