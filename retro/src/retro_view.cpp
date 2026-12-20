#include "retro_view.h"
#include "session.h"

#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>
#include <cmath>

RetroView::RetroView(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
}

void RetroView::setSession(Session *s)
{
    if (s == m_session) return;
    if (m_session)
        disconnect(m_session, nullptr, this, nullptr);
    m_session = s;
    // Yeni kare gelince yeniden çiz. Hedef yapıda tersine dönecek: dikey eşitleme
    // emülasyonu sürecek (dokümandaki "Kare zamanlaması").
    if (m_session) {
        connect(m_session, &Session::frameReady, this, &QQuickItem::update);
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
    if (m == m_mode) return;
    m_mode = m;
    emit scaleModeChanged();
    update();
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

QSGNode *RetroView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    // Kök: siyah zemin (kenar boşlukları). Oyun dokusu ilk kare gelince
    // eklenir: dokusuz bir QSGSimpleTextureNode bazı çizicilerde çöküyor.
    auto *bg = static_cast<QSGSimpleRectNode *>(old);
    if (!bg)
        bg = new QSGSimpleRectNode(boundingRect(), Qt::black);
    bg->setRect(boundingRect());
    auto *tex = static_cast<QSGSimpleTextureNode *>(bg->firstChild());

    // Oturum null olabilir (kapanış); çekirdeğe dokunmadan çiz.
    if (m_session && m_session->host().video().takeLatest(m_frame)) {
        // XRGB8888 = QImage::Format_RGB32 (aynı bayt düzeni)
        m_image = QImage(reinterpret_cast<const uchar *>(m_frame.pixels.data()),
                         int(m_frame.width), int(m_frame.height),
                         int(m_frame.width * 4), QImage::Format_RGB32).copy();
        if (!tex) {
            tex = new QSGSimpleTextureNode;
            tex->setOwnsTexture(true);
            tex->setFiltering(QSGTexture::Nearest);  // keskin piksel
            bg->appendChildNode(tex);
        }
        tex->setTexture(window()->createTextureFromImage(m_image));
    }
    if (tex) {
        const double aspect = m_session ? m_session->host().avInfo().geometry.aspect_ratio : 0.0;
        tex->setRect(targetRect(size(), m_image.size(), aspect, m_mode));
    }
    return bg;
}
